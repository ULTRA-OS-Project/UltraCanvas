// PixelFX/PixelFXPage.cpp
// PixelFX::Page - how far a scanned page lies askew, and where it lies.
//
// libvips has neither, so the two are worked out here on a small copy of the
// picture's pixels, with plain arithmetic; libvips makes that copy and turns
// the picture.
//
// Skew: every dark pixel with a light one below it is the foot of something -
// mostly of a letter, standing on its line. Looked along the right angle, the
// feet of a line fall together; along any other they spread. So the angle is
// the one at which they gather most (Postl's projection profile, over feet
// rather than ink, which a picture on the page would drown). The same is done
// sideways, over right-hand edges, for pages turned by 90 degrees, for
// columns and for vertical writing, and the clearer of the two is taken.
//
// Bounds: a strip along at least one side of the picture is one plain colour,
// the background; what differs from it, in one piece, is the sheet; the
// smallest rectangle around that piece, at any angle, is where it lies.
// Author: UltraCanvas Framework

#include "PixelFX/PixelFX.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

namespace PixelFX {
    namespace Page {

        namespace {

            constexpr double kPi = 3.14159265358979323846;

            // The longest side of the copy the skew is measured on: 10 point
            // text on an A4 sheet is still eight pixels high there.
            constexpr int kSkewSide = 1400;
            constexpr int kBoundsSide = 700;
            // Between photos, which reached 1.9 by the chance of their shapes,
            // and print: a till receipt of five short lines has 2, a letter 3
            // to 5.
            constexpr double kMinConfidence = 1.9;
            constexpr size_t kMinFeet = 120;
            // How much lighter the pixel beside it is, out of 255.
            constexpr int kEdge = 20;
            constexpr size_t kMaxFeet = 120000;

            double Radians(double degrees) { return degrees * kPi / 180.0; }

            // The picture as 8-bit sRGB or grey, without transparency, no
            // longer than `side`.
            struct SmallCopy {
                int width = 0, height = 0, bands = 0;
                double scale = 1.0;     // pixels here for one of the picture
                std::vector<uint8_t> pixels;

                const uint8_t* At(int x, int y) const {
                    return pixels.data() +
                           (static_cast<size_t>(y) * width + x) * static_cast<size_t>(bands);
                }
            };

            vips::VImage AsScreenColours(vips::VImage image, bool grey) {
                // A picture out of a filter may have lost what its bands mean.
                const VipsInterpretation meant = vips_image_guess_interpretation(image.get_image());
                if (meant != image.interpretation()) {
                    image = image.copy(vips::VImage::option()->set("interpretation", meant));
                }
                if (image.has_alpha()) {
                    const double white = image.format() == VIPS_FORMAT_USHORT ? 65535.0 : 255.0;
                    image = image.flatten(vips::VImage::option()
                                              ->set("background", white)
                                              ->set("max_alpha", white));
                }
                image = image.colourspace(grey ? VIPS_INTERPRETATION_B_W : VIPS_INTERPRETATION_sRGB);
                return image.cast(VIPS_FORMAT_UCHAR);
            }

            SmallCopy MakeSmallCopy(const vips::VImage& image, int side, bool grey) {
                SmallCopy copy;
                copy.scale = std::min(1.0, static_cast<double>(side) /
                                               std::max(image.width(), image.height()));
                vips::VImage reduced = copy.scale < 1.0 ? image.resize(copy.scale) : image;
                reduced = AsScreenColours(reduced, grey);
                copy.width = reduced.width();
                copy.height = reduced.height();
                copy.bands = reduced.bands();
                size_t size = 0;
                void* memory = reduced.write_to_memory(&size);
                if (memory) {
                    copy.pixels.assign(static_cast<uint8_t*>(memory),
                                       static_cast<uint8_t*>(memory) + size);
                    g_free(memory);
                }
                if (size < static_cast<size_t>(copy.width) * copy.height * copy.bands) {
                    copy.width = copy.height = 0;
                }
                return copy;
            }

            // ================================================================
            // SKEW
            // ================================================================

            // Dark against its surroundings, so a shadow over half the page
            // does not turn that half black.
            std::vector<uint8_t> FindInk(const SmallCopy& page) {
                const int w = page.width, h = page.height;
                std::vector<uint32_t> sums(static_cast<size_t>(w + 1) * (h + 1), 0);
                const auto sum = [&](int x, int y) -> uint32_t& {
                    return sums[static_cast<size_t>(y) * (w + 1) + x];
                };
                for (int y = 0; y < h; ++y) {
                    uint32_t row = 0;
                    for (int x = 0; x < w; ++x) {
                        row += *page.At(x, y);
                        sum(x + 1, y + 1) = sum(x + 1, y) + row;
                    }
                }
                const int reach = std::max(6, std::max(w, h) / 50);
                std::vector<uint8_t> ink(static_cast<size_t>(w) * h, 0);
                for (int y = 0; y < h; ++y) {
                    const int top = std::max(0, y - reach), bottom = std::min(h, y + reach + 1);
                    for (int x = 0; x < w; ++x) {
                        const int left = std::max(0, x - reach), right = std::min(w, x + reach + 1);
                        const uint32_t total =
                            sum(right, bottom) - sum(left, bottom) - sum(right, top) + sum(left, top);
                        const double mean = static_cast<double>(total) / ((bottom - top) * (right - left));
                        ink[static_cast<size_t>(y) * w + x] = *page.At(x, y) < mean * 0.85 - 6.0;
                    }
                }
                return ink;
            }

            // A foot: where it is along the line (from the middle of the
            // page), and across it.
            struct Foot {
                float along;
                float across;
            };

            // How sharply the feet gather into lines when the page is looked
            // at along `degrees`. Comparable between angles, not pages.
            double Gathering(const std::vector<Foot>& feet, int span, double degrees,
                             std::vector<uint32_t>& lines) {
                const float slope = static_cast<float>(std::tan(Radians(degrees)));
                // Far enough either side for the steepest angle.
                const float offset = static_cast<float>(span);
                lines.assign(static_cast<size_t>(span) * 3 + 2, 0);
                for (const Foot& foot : feet) {
                    const float line = foot.across - foot.along * slope + offset;
                    if (line >= 0.0f) {
                        const size_t index = static_cast<size_t>(line);
                        if (index < lines.size()) ++lines[index];
                    }
                }
                double total = 0.0;
                for (uint32_t count : lines) total += static_cast<double>(count) * count;
                return total;
            }

            Skew MeasureDirection(std::vector<Foot> feet, int span, double maxAngle) {
                Skew skew;
                if (feet.size() < kMinFeet) return skew;
                // Every n-th of a page with very many, so they stay spread
                // over all of it.
                if (feet.size() > kMaxFeet) {
                    const size_t step = feet.size() / kMaxFeet + 1;
                    size_t kept = 0;
                    for (size_t i = 0; i < feet.size(); i += step) feet[kept++] = feet[i];
                    feet.resize(kept);
                }

                std::vector<uint32_t> lines;
                constexpr double kCoarse = 0.25, kFine = 0.02;
                const int steps = static_cast<int>(std::lround(maxAngle / kCoarse));
                std::vector<double> scores;
                scores.reserve(static_cast<size_t>(steps) * 2 + 1);
                for (int i = -steps; i <= steps; ++i) {
                    scores.push_back(Gathering(feet, span, i * kCoarse, lines));
                }
                const size_t best = static_cast<size_t>(
                    std::max_element(scores.begin(), scores.end()) - scores.begin());
                std::vector<double> sorted = scores;
                std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
                const double usual = sorted[sorted.size() / 2];

                double angle = (static_cast<int>(best) - steps) * kCoarse;
                double peak = scores[best];
                const double around = angle;
                for (double candidate = around - kCoarse; candidate <= around + kCoarse;
                     candidate += kFine) {
                    const double score = Gathering(feet, span, candidate, lines);
                    if (score > peak) {
                        peak = score;
                        angle = candidate;
                    }
                }
                skew.confidence = usual > 0.0 ? peak / usual : 1.0;
                // At the limit the best angle is most likely one beyond it.
                skew.found = skew.confidence >= kMinConfidence && best > 0 &&
                             best + 1 < scores.size();
                skew.angle = angle;
                return skew;
            }

            // ================================================================
            // TURNING
            // ================================================================

            // What paper looks like in this picture, in its own bands: the
            // middle of its lighter half.
            std::vector<double> PaperColour(const vips::VImage& image) {
                const bool deep = image.format() == VIPS_FORMAT_USHORT;
                const int colours = image.bands() - (image.has_alpha() ? 1 : 0);
                std::vector<double> colour;
                if (image.interpretation() == VIPS_INTERPRETATION_CMYK) {
                    colour.assign(static_cast<size_t>(colours), 0.0);   // no ink
                } else {
                    const SmallCopy copy = MakeSmallCopy(image, 200, colours < 3);
                    const size_t count = static_cast<size_t>(copy.width) * copy.height;
                    std::vector<size_t> order(count);
                    std::iota(order.begin(), order.end(), size_t{0});
                    const auto light = [&](size_t i) {
                        int sum = 0;
                        for (int b = 0; b < copy.bands; ++b) sum += copy.pixels[i * copy.bands + b];
                        return sum;
                    };
                    if (count > 0) {
                        // A quarter from the lightest.
                        std::nth_element(order.begin(), order.begin() + count / 4, order.end(),
                                         [&](size_t a, size_t b) { return light(a) > light(b); });
                    }
                    for (int b = 0; b < colours; ++b) {
                        const double value =
                            count > 0 ? copy.pixels[order[count / 4] * copy.bands +
                                                    std::min(b, copy.bands - 1)]
                                      : 255.0;
                        colour.push_back(deep ? value * 257.0 : value);
                    }
                }
                if (image.has_alpha()) colour.push_back(deep ? 65535.0 : 255.0);
                return colour;
            }

            // `width` by `height` pixels of the picture around a point of it,
            // turned anticlockwise by `angle`; `beyond` is what lies around it.
            PFXImage TurnedPart(const vips::VImage& image, double centreX, double centreY,
                                int width, int height, double angle,
                                const std::vector<double>& beyond) {
                const double c = std::cos(Radians(angle)), s = std::sin(Radians(angle));
                // libvips puts a pixel's value at its corner, this counts from
                // its middle: half a pixel either way.
                return PFXImage(image.affine(
                    {c, s, -s, c},
                    vips::VImage::option()
                        ->set("interpolate", vips::VInterpolate::new_from_name("bicubic"))
                        ->set("oarea", std::vector<int>{0, 0, width, height})
                        ->set("idx", 0.5 - centreX)
                        ->set("idy", 0.5 - centreY)
                        ->set("odx", width / 2.0 - 0.5)
                        ->set("ody", height / 2.0 - 0.5)
                        ->set("background", beyond)
                        ->set("extend", VIPS_EXTEND_BACKGROUND)));
            }

            // ================================================================
            // BOUNDS
            // ================================================================

            struct Point {
                double x, y;
            };

            double Cross(const Point& o, const Point& a, const Point& b) {
                return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
            }

            std::vector<Point> ConvexHull(std::vector<Point> points) {
                std::sort(points.begin(), points.end(), [](const Point& a, const Point& b) {
                    return a.x < b.x || (a.x == b.x && a.y < b.y);
                });
                if (points.size() < 3) return points;
                std::vector<Point> hull(points.size() * 2);
                size_t k = 0;
                for (const Point& p : points) {
                    while (k >= 2 && Cross(hull[k - 2], hull[k - 1], p) <= 0) --k;
                    hull[k++] = p;
                }
                const size_t lower = k + 1;
                for (size_t i = points.size() - 1; i-- > 0;) {
                    while (k >= lower && Cross(hull[k - 2], hull[k - 1], points[i]) <= 0) --k;
                    hull[k++] = points[i];
                }
                hull.resize(k - 1);
                return hull;
            }

            // The smallest rectangle around a hull, which lies along one of
            // its edges.
            Bounds SmallestRectangle(const std::vector<Point>& hull) {
                Bounds best;
                double bestArea = 0.0;
                for (size_t i = 0; i < hull.size(); ++i) {
                    const Point& from = hull[i];
                    const Point& to = hull[(i + 1) % hull.size()];
                    const double length = std::hypot(to.x - from.x, to.y - from.y);
                    if (length <= 0.0) continue;
                    const double ux = (to.x - from.x) / length, uy = (to.y - from.y) / length;
                    double left = 1e18, right = -1e18, top = 1e18, bottom = -1e18;
                    for (const Point& p : hull) {
                        const double along = p.x * ux + p.y * uy;
                        const double across = -p.x * uy + p.y * ux;
                        left = std::min(left, along);
                        right = std::max(right, along);
                        top = std::min(top, across);
                        bottom = std::max(bottom, across);
                    }
                    const double area = (right - left) * (bottom - top);
                    if (best.found && area >= bestArea) continue;
                    bestArea = area;
                    best.found = true;
                    const double along = (left + right) / 2.0, across = (top + bottom) / 2.0;
                    best.centreX = along * ux - across * uy;
                    best.centreY = along * uy + across * ux;
                    best.width = right - left;
                    best.height = bottom - top;
                    best.angle = std::atan2(uy, ux) * 180.0 / kPi;
                }
                // The edge may be any of the four sides: turned by quarters
                // until it is the one that is nearly level.
                while (best.angle > 45.0) {
                    best.angle -= 90.0;
                    std::swap(best.width, best.height);
                }
                while (best.angle <= -45.0) {
                    best.angle += 90.0;
                    std::swap(best.width, best.height);
                }
                return best;
            }

            bool Inside(const Bounds& bounds, double x, double y, double margin) {
                const double c = std::cos(Radians(bounds.angle)), s = std::sin(Radians(bounds.angle));
                const double dx = x - bounds.centreX, dy = y - bounds.centreY;
                return std::abs(dx * c + dy * s) <= bounds.width / 2.0 + margin &&
                       std::abs(-dx * s + dy * c) <= bounds.height / 2.0 + margin;
            }

            struct Background {
                std::array<int, 3> colour{};
                int tolerance = 0;
            };

            // The colour of a strip along one side, when it is one colour.
            bool PlainStrip(const SmallCopy& copy, int left, int top, int width, int height,
                            Background& out) {
                std::array<std::vector<int>, 3> values;
                for (int y = top; y < top + height; ++y) {
                    for (int x = left; x < left + width; ++x) {
                        for (int b = 0; b < 3; ++b) values[b].push_back(copy.At(x, y)[b]);
                    }
                }
                const size_t middle = values[0].size() / 2;
                int spread = 0;
                for (int b = 0; b < 3; ++b) {
                    std::nth_element(values[b].begin(), values[b].begin() + middle, values[b].end());
                    out.colour[b] = values[b][middle];
                    for (int& value : values[b]) value = std::abs(value - out.colour[b]);
                    std::nth_element(values[b].begin(), values[b].begin() + middle, values[b].end());
                    spread = std::max(spread, values[b][middle]);
                }
                out.tolerance = std::max(18, spread * 5);
                if (spread > 12) return false;
                size_t like = 0;
                for (int y = top; y < top + height; ++y) {
                    for (int x = left; x < left + width; ++x) {
                        const uint8_t* p = copy.At(x, y);
                        bool same = true;
                        for (int b = 0; b < 3; ++b) {
                            same = same && std::abs(p[b] - out.colour[b]) <= out.tolerance;
                        }
                        like += same;
                    }
                }
                return like * 100 >= static_cast<size_t>(width) * height * 85;
            }

            // The sheet on one background; not found when what lies on it is
            // no sheet.
            Bounds SheetOn(const SmallCopy& copy, const Background& background) {
                const int w = copy.width, h = copy.height;
                const size_t count = static_cast<size_t>(w) * h;
                std::vector<uint8_t> differs(count, 0);
                for (size_t i = 0; i < count; ++i) {
                    const uint8_t* p = copy.pixels.data() + i * 3;
                    for (int b = 0; b < 3; ++b) {
                        if (std::abs(p[b] - background.colour[b]) > background.tolerance) differs[i] = 1;
                    }
                }

                // Its pieces. One of half a percent of the picture or more is
                // (part of) the sheet; a smaller one is dust - or a letter.
                struct Piece {
                    size_t size;
                    size_t seed;
                };
                std::vector<Point> outline;
                std::vector<Piece> little;
                std::vector<size_t> queue;
                size_t sheet = 0;
                for (size_t start = 0; start < count; ++start) {
                    if (differs[start] != 1) continue;
                    queue.assign(1, start);
                    differs[start] = 2;
                    for (size_t at = 0; at < queue.size(); ++at) {
                        const size_t i = queue[at];
                        const int x = static_cast<int>(i % w), y = static_cast<int>(i / w);
                        const auto visit = [&](size_t next) {
                            if (differs[next] == 1) {
                                differs[next] = 2;
                                queue.push_back(next);
                            }
                        };
                        if (x > 0) visit(i - 1);
                        if (x + 1 < w) visit(i + 1);
                        if (y > 0) visit(i - w);
                        if (y + 1 < h) visit(i + w);
                    }
                    if (queue.size() * 200 < count) {
                        if (queue.size() >= 3) little.push_back({queue.size(), start});
                        continue;
                    }
                    sheet += queue.size();
                    // Each row's two ends are all the hull needs.
                    std::vector<std::pair<int, int>> ends(static_cast<size_t>(h), {w, -1});
                    for (size_t i : queue) {
                        auto& [first, last] = ends[i / w];
                        first = std::min(first, static_cast<int>(i % w));
                        last = std::max(last, static_cast<int>(i % w));
                    }
                    for (int y = 0; y < h; ++y) {
                        const auto& [first, last] = ends[static_cast<size_t>(y)];
                        if (last < 0) continue;
                        for (const double edge : {0.0, 1.0}) {
                            outline.push_back({static_cast<double>(first), y + edge});
                            outline.push_back({last + 1.0, y + edge});
                        }
                    }
                }
                if (outline.empty()) return Bounds();
                Bounds bounds = SmallestRectangle(ConvexHull(std::move(outline)));
                if (!bounds.found) return bounds;

                // A sheet fills its rectangle but for its print; words and
                // pictures scattered over a page do not. And a sheet has
                // nothing beside it but a little dust: what does is a picture
                // on a page, with its caption.
                const double area = bounds.width * bounds.height;
                size_t beside = 0;
                for (const Piece& piece : little) {
                    beside += !Inside(bounds, static_cast<double>(piece.seed % w),
                                      static_cast<double>(piece.seed / w), 2.0);
                }
                bounds.found = sheet >= area * 0.6 && area >= count * 0.01 &&
                               area <= count * 0.985 && beside <= 8;
                return bounds;
            }

        } // namespace

        Skew FindSkew(const PFXImage& image, double maxAngle) {
            if (!image.IsValid() || image.width() < 32 || image.height() < 32) return Skew();
            maxAngle = std::clamp(std::abs(maxAngle), 1.0, 45.0);
            try {
                const SmallCopy page = MakeSmallCopy(image, kSkewSide, true);
                const int w = page.width, h = page.height;
                if (w < 16 || h < 16) return Skew();
                const std::vector<uint8_t> ink = FindInk(page);

                // Not at the very edge: a scanner leaves its own straight
                // lines there.
                const int marginX = std::max(1, w / 40), marginY = std::max(1, h / 40);
                std::vector<Foot> feet, sides;
                for (int y = marginY; y < h - marginY - 1; ++y) {
                    const uint8_t* row = ink.data() + static_cast<size_t>(y) * w;
                    for (int x = marginX; x < w - marginX - 1; ++x) {
                        if (!row[x]) continue;
                        // Print ends at an edge; the shapes in a photo fade.
                        const int shade = *page.At(x, y);
                        // Clockwise, a line of text sinks to the right ...
                        if (!row[x + w] && *page.At(x, y + 1) - shade >= kEdge) {
                            feet.push_back({x - w / 2.0f, static_cast<float>(y)});
                        }
                        // ... and an upright edge leans to the left going down.
                        if (!row[x + 1] && *page.At(x + 1, y) - shade >= kEdge) {
                            sides.push_back({h / 2.0f - y, static_cast<float>(x)});
                        }
                    }
                }
                const int span = std::max(w, h);
                const Skew level = MeasureDirection(std::move(feet), span, maxAngle);
                const Skew upright = MeasureDirection(std::move(sides), span, maxAngle);
                Skew skew = level.confidence >= upright.confidence ? level : upright;
                if (!skew.found) skew.angle = 0.0;
                return skew;
            } catch (const vips::VError& e) {
                throw PixelFXException("Could not measure the page: " + std::string(e.what()));
            }
        }

        PFXImage Straighten(const PFXImage& image, double angle, bool clearCorners) {
            if (!image.IsValid() || angle == 0.0) return image;
            try {
                // affine() premultiplies a picture with an alpha band itself, so
                // the colour hidden in what is transparent stays out of the edges.
                const std::vector<double> beyond =
                    clearCorners && image.has_alpha()
                        ? std::vector<double>(static_cast<size_t>(image.bands()), 0.0)
                        : PaperColour(image);
                return TurnedPart(image, image.width() / 2.0, image.height() / 2.0, image.width(),
                                  image.height(), angle, beyond);
            } catch (const vips::VError& e) {
                throw PixelFXException("Could not straighten the page: " + std::string(e.what()));
            }
        }

        Bounds FindBounds(const PFXImage& image) {
            if (!image.IsValid() || image.width() < 32 || image.height() < 32) return Bounds();
            try {
                const SmallCopy copy = MakeSmallCopy(image, kBoundsSide, false);
                const int w = copy.width, h = copy.height;
                if (w < 16 || h < 16 || copy.bands != 3) return Bounds();

                // A sheet laid into the corner of the glass leaves background
                // on two sides, a letter on an A4 glass on one. So each side
                // is asked, and of several answers the largest sheet is it.
                const int across = std::max(2, w / 100), down = std::max(2, h / 100);
                const std::array<std::array<int, 4>, 4> strips = {{{0, 0, w, down},
                                                                   {0, h - down, w, down},
                                                                   {0, 0, across, h},
                                                                   {w - across, 0, across, h}}};
                Bounds best;
                for (const auto& strip : strips) {
                    Background background;
                    if (!PlainStrip(copy, strip[0], strip[1], strip[2], strip[3], background)) continue;
                    const Bounds found = SheetOn(copy, background);
                    if (found.found &&
                        (!best.found || found.width * found.height > best.width * best.height)) {
                        best = found;
                    }
                }
                if (!best.found) return best;
                // Half a small pixel in on every side: the outermost ones are
                // part sheet, part background.
                best.width = std::max(1.0, (best.width - 1.0) / copy.scale);
                best.height = std::max(1.0, (best.height - 1.0) / copy.scale);
                best.centreX /= copy.scale;
                best.centreY /= copy.scale;
                return best;
            } catch (const vips::VError& e) {
                throw PixelFXException("Could not find the page: " + std::string(e.what()));
            }
        }

        PFXImage CropToBounds(const PFXImage& image, const Bounds& bounds) {
            if (!image.IsValid() || !bounds.found) return image;
            const int width = std::max(1, static_cast<int>(std::lround(bounds.width)));
            const int height = std::max(1, static_cast<int>(std::lround(bounds.height)));
            try {
                // Not turned noticeably: cut out, every pixel as it was.
                if (std::abs(bounds.angle) < 0.1) {
                    const int left = std::clamp(
                        static_cast<int>(std::lround(bounds.centreX - bounds.width / 2.0)), 0,
                        image.width() - 1);
                    const int top = std::clamp(
                        static_cast<int>(std::lround(bounds.centreY - bounds.height / 2.0)), 0,
                        image.height() - 1);
                    return PFXImage(image.extract_area(left, top, std::min(width, image.width() - left),
                                                       std::min(height, image.height() - top)));
                }
                return TurnedPart(image, bounds.centreX, bounds.centreY, width, height, bounds.angle,
                                  PaperColour(image));
            } catch (const vips::VError& e) {
                throw PixelFXException("Could not cut out the page: " + std::string(e.what()));
            }
        }

    } // namespace Page
} // namespace PixelFX
