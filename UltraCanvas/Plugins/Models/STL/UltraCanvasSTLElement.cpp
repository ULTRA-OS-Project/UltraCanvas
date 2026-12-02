// Plugins/Models/STL/UltraCanvasSTLElement.cpp
// Implementation of the STL viewer element (GL viewer + non-GL fallback)
// Version: 1.1.0 - Android: OpenGL ES 3 headers and GLSL ES 3.00 shaders
// Version: 1.0.0
// Last Modified: 2026-10-15
// Author: UltraCanvas Framework

#include "UltraCanvasSTLElement.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasModelPreview.h"   // which formats reach LoadFromFile
#include "UltraCanvasModelRaster.h"    // and how the non-GL build draws them

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// GL headers must live at global scope (not inside namespace UltraCanvas).
// Include strategy matches libspecific/GL/GLFramebuffer.cpp.
#ifdef ULTRACANVAS_ENABLE_GL
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
    // OpenGL ES 3 (the EGL context GLContextManagerEGL_Android creates - on
    // iOS through ANGLE on Metal, ahead of the __APPLE__ branch below, which
    // is macOS's desktop GL): every call below is in it.
    #include <GLES3/gl3.h>
#elif defined(__APPLE__)
    #include <OpenGL/gl3.h>
    #include <OpenGL/gl3ext.h>
#elif defined(_WIN32)
    #include <GL/glew.h>
#else
    #ifndef GL_GLEXT_PROTOTYPES
    #define GL_GLEXT_PROTOTYPES
    #endif
    #include <GL/gl.h>
    #include <GL/glext.h>
#endif

// The shaders' first lines: GLSL 3.30 on desktop OpenGL, GLSL ES 3.00 (with a
// float precision, which ES fragment shaders must name) on OpenGL ES.
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
    #define UC_STL_GLSL_VERTEX   "#version 300 es\n"
    #define UC_STL_GLSL_FRAGMENT "#version 300 es\nprecision highp float;\n"
#else
    #define UC_STL_GLSL_VERTEX   "#version 330 core\n"
    #define UC_STL_GLSL_FRAGMENT "#version 330 core\n"
#endif
#endif // ULTRACANVAS_ENABLE_GL

namespace UltraCanvas {

#ifdef ULTRACANVAS_ENABLE_GL

namespace {

    constexpr float kPi = 3.14159265358979323846f;

    const char* kVertexShader =
        UC_STL_GLSL_VERTEX
        "layout(location = 0) in vec3 aPos;\n"
        "layout(location = 1) in vec3 aNormal;\n"
        "uniform mat4 uMVP;\n"
        "uniform mat4 uModel;\n"
        "out vec3 vNormal;\n"
        "void main() {\n"
        "    gl_Position = uMVP * vec4(aPos, 1.0);\n"
        "    vNormal = mat3(uModel) * aNormal;\n"
        "}\n";

    const char* kFragmentShader =
        UC_STL_GLSL_FRAGMENT
        "in vec3 vNormal;\n"
        "uniform vec3 uLightDir;\n"
        "uniform vec3 uColor;\n"
        "out vec4 FragColor;\n"
        "void main() {\n"
        "    vec3 N = normalize(vNormal);\n"
        "    vec3 L = normalize(uLightDir);\n"
        "    float diff = abs(dot(N, L));\n"   // two-sided shading
        "    float ambient = 0.28;\n"
        "    vec3 c = uColor * (ambient + 0.72 * diff);\n"
        "    FragColor = vec4(c, 1.0);\n"
        "}\n";

    unsigned int CompileShader(unsigned int type, const char* src) {
        unsigned int shader = glCreateShader(type);
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);
        int ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = {0};
            glGetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
            debugOutput << "[STL] Shader compile failed: " << log << std::endl;
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    unsigned int LinkProgram(unsigned int vs, unsigned int fs) {
        unsigned int prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        int ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = {0};
            glGetProgramInfoLog(prog, sizeof(log) - 1, nullptr, log);
            debugOutput << "[STL] Program link failed: " << log << std::endl;
            glDeleteProgram(prog);
            return 0;
        }
        return prog;
    }

} // anonymous namespace

UltraCanvasSTLElement::UltraCanvasSTLElement(const std::string& identifier,
                                             float x, float y, float width, float height)
    : UltraCanvasGLSurface(identifier, x, y, width, height) {
    // 3.3 core with depth buffer (the GLSurface default) is exactly what we need.
    SetRenderMode(RenderMode::OnDemand);
}

UltraCanvasSTLElement::~UltraCanvasSTLElement() = default;

bool UltraCanvasSTLElement::LoadFromFile(const std::string& filePath) {
    // Named for STL and no longer limited to it: the seam reads .stl here in
    // core and hands everything else to the Models plugin when one is
    // registered. The element only ever wanted a triangle buffer, so nothing
    // about it has to change to show an OBJ or an FBX.
    Mesh3D mesh;
    if (!LoadModelPreviewMesh(filePath, mesh)) {
        const std::string error = "no reader for this file, or it holds no triangles";
        if (onLoadError) onLoadError(error);
        debugOutput << "[STL] Load failed: " << error << std::endl;
        return false;
    }
    SetMesh(mesh);
    if (onLoadComplete) onLoadComplete();
    return true;
}

void UltraCanvasSTLElement::SetMesh(const Mesh3D& mesh) {
    mesh_ = mesh;
    if (!mesh_.bounds.IsValid()) mesh_.ComputeBounds();
    meshDirty_ = true;
    ResetCameraToFit();
    RequestRender();
}

bool UltraCanvasSTLElement::SaveToFile(const std::string& filePath, STLFormat format,
                                       std::string* outError) const {
    return UltraCanvasSTLLoader::Save(filePath, mesh_, format, outError);
}

void UltraCanvasSTLElement::SetAutoRotate(bool enable) {
    autoRotate_ = enable;
    SetRenderMode(enable ? RenderMode::Continuous : RenderMode::OnDemand);
    RequestRender();
}

void UltraCanvasSTLElement::ResetCameraToFit() {
    target_ = Vec3{0.0f, 0.0f, 0.0f};   // model is centered at origin in model space
    // With the model normalized to a unit-ish radius, a distance of ~3 frames it.
    distance_ = 3.0f;
    yaw_ = 0.6f;
    pitch_ = 0.4f;
}

void UltraCanvasSTLElement::OnGLInit() {
    unsigned int vs = CompileShader(GL_VERTEX_SHADER, kVertexShader);
    unsigned int fs = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (vs && fs) {
        program_ = LinkProgram(vs, fs);
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);

    if (program_) {
        uMVP_ = glGetUniformLocation(program_, "uMVP");
        uModel_ = glGetUniformLocation(program_, "uModel");
        uLightDir_ = glGetUniformLocation(program_, "uLightDir");
        uColor_ = glGetUniformLocation(program_, "uColor");
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vboPositions_);
    glGenBuffers(1, &vboNormals_);
    glGenBuffers(1, &ebo_);

    glReady_ = (program_ != 0);
    meshDirty_ = true;
}

void UltraCanvasSTLElement::UploadMesh() {
    if (!glReady_ || mesh_.Empty()) {
        indexCount_ = 0;
        meshDirty_ = false;
        return;
    }

    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vboPositions_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh_.positions.size() * sizeof(Vec3)),
                 mesh_.positions.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, vboNormals_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh_.normals.size() * sizeof(Vec3)),
                 mesh_.normals.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3), (void*)0);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh_.indices.size() * sizeof(uint32_t)),
                 mesh_.indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);

    indexCount_ = static_cast<int>(mesh_.indices.size());
    meshDirty_ = false;
}

void UltraCanvasSTLElement::OnGLRender(const RenderSurfaceInfo& info) {
    if (meshDirty_) UploadMesh();

    glViewport(0, 0, info.width, info.height);
    glClearColor(0.12f, 0.13f, 0.16f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (!glReady_ || indexCount_ == 0) return;

    glEnable(GL_DEPTH_TEST);

    if (autoRotate_) {
        yaw_ += static_cast<float>(info.deltaTime) * 0.6f;
    }

    // Model space: center the mesh at the origin and normalize its size.
    Vec3 center = mesh_.bounds.Center();
    float radius = mesh_.bounds.Radius();
    float invR = (radius > 1e-6f) ? (1.0f / radius) : 1.0f;

    Mat4 normModel = Mat4::Scale(invR) * Mat4::Translation(-center.x, -center.y, -center.z);
    // Stand the model up before posing it: this camera has +Y on screen, so a
    // Z-up mesh needs -90 degrees about X or it faces the floor. Applied after
    // centring, and a uniform scale, so the framing above is unaffected.
    Mat4 upright = (mesh_.upAxis == MeshUpAxis::ZUp)
                   ? Mat4::RotationX(-kPi * 0.5f) : Mat4();
    Mat4 rot = Mat4::RotationY(yaw_) * Mat4::RotationX(pitch_);
    Mat4 model = rot * upright * normModel;

    float aspect = (info.height > 0)
                   ? static_cast<float>(info.width) / static_cast<float>(info.height)
                   : 1.0f;
    Mat4 proj = Mat4::Perspective(45.0f * kPi / 180.0f, aspect, 0.05f, 100.0f);
    Mat4 view = Mat4::LookAt(Vec3{0.0f, 0.0f, distance_},
                             Vec3{0.0f, 0.0f, 0.0f},
                             Vec3{0.0f, 1.0f, 0.0f});
    Mat4 mvp = proj * view * model;

    glUseProgram(program_);
    glUniformMatrix4fv(uMVP_, 1, GL_FALSE, mvp.m);
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, model.m);
    glUniform3f(uLightDir_, 0.4f, 0.7f, 1.0f);
    glUniform3f(uColor_, modelColor_.x, modelColor_.y, modelColor_.z);

    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
    glUseProgram(0);
}

void UltraCanvasSTLElement::OnGLCleanup() {
    if (ebo_) { glDeleteBuffers(1, &ebo_); ebo_ = 0; }
    if (vboNormals_) { glDeleteBuffers(1, &vboNormals_); vboNormals_ = 0; }
    if (vboPositions_) { glDeleteBuffers(1, &vboPositions_); vboPositions_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    if (program_) { glDeleteProgram(program_); program_ = 0; }
    glReady_ = false;
}

void UltraCanvasSTLElement::SetViewPose(const ModelViewPose& pose) {
    yaw_ = pose.yaw;
    const float limit = kPi * 0.5f - 0.01f;
    pitch_ = std::clamp(pose.pitch, -limit, limit);
    distance_ = std::clamp(pose.distance, 0.2f, 50.0f);
    RequestRender();
}

bool UltraCanvasSTLElement::OnEvent(const UCEvent& event) {
    switch (event.type) {
        case UCEventType::MouseDown:
            if (event.button == UCMouseButton::Left) {
                dragging_ = true;
                lastMouseX_ = event.pointer.x;
                lastMouseY_ = event.pointer.y;
                return true;
            }
            break;
        case UCEventType::MouseUp:
            if (event.button == UCMouseButton::Left) {
                dragging_ = false;
                return true;
            }
            break;
        case UCEventType::MouseMove:
            if (dragging_) {
                int dx = event.pointer.x - lastMouseX_;
                int dy = event.pointer.y - lastMouseY_;
                lastMouseX_ = event.pointer.x;
                lastMouseY_ = event.pointer.y;
                yaw_ += dx * 0.01f;
                pitch_ += dy * 0.01f;
                const float limit = kPi * 0.5f - 0.01f;
                if (pitch_ > limit) pitch_ = limit;
                if (pitch_ < -limit) pitch_ = -limit;
                RequestRender();
                return true;
            }
            break;
        case UCEventType::MouseWheel: {
            // Wheel zoom: positive delta zooms in. The dolly eases in rather
            // than stepping (see UltraCanvasSmoothScroll.h).
            if (!dollyAnim_.IsBound()) {
                dollyAnim_.Bind([this](double f) {
                                    distance_ = std::clamp(
                                            static_cast<float>(distance_ * f), 0.2f, 50.0f);
                                },
                                [this] { RequestRender(); });
            }
            dollyAnim_.ZoomBy((event.wheelDelta > 0) ? 0.9 : 1.1, distance_, 0.2, 50.0);
            return true;
        }
        default:
            break;
    }
    return UltraCanvasGLSurface::OnEvent(event);
}

#else // !ULTRACANVAS_ENABLE_GL

// ===== NON-GL FALLBACK =====

UltraCanvasSTLElement::UltraCanvasSTLElement(const std::string& identifier,
                                             float x, float y, float width, float height)
    : UltraCanvasUIElement(identifier, x, y, width, height) {}

bool UltraCanvasSTLElement::LoadFromFile(const std::string& filePath) {
    // Same widening as the GL build above - the summary this fallback draws is
    // of whatever mesh arrived, whichever reader produced it.
    Mesh3D mesh;
    if (!LoadModelPreviewMesh(filePath, mesh)) {
        if (onLoadError)
            onLoadError("no reader for this file, or it holds no triangles");
        return false;
    }
    SetMesh(mesh);
    if (onLoadComplete) onLoadComplete();
    return true;
}

void UltraCanvasSTLElement::SetMesh(const Mesh3D& mesh) {
    mesh_ = mesh;
    if (!mesh_.bounds.IsValid()) mesh_.ComputeBounds();
    InvalidateRender();
}

void UltraCanvasSTLElement::InvalidateRender() {
    rendered_.reset();
    renderedWidth_ = renderedHeight_ = 0;
}

void UltraCanvasSTLElement::SetViewPose(const ModelViewPose& pose) {
    constexpr float kHalfPi = 1.5707963267948966f;
    pose_.yaw = pose.yaw;
    pose_.pitch = std::clamp(pose.pitch, -(kHalfPi - 0.01f), kHalfPi - 0.01f);
    pose_.distance = std::clamp(pose.distance, 0.2f, 50.0f);
    InvalidateRender();
    RequestRedraw();
}

bool UltraCanvasSTLElement::OnEvent(const UCEvent& event) {
    // The same gestures the GL build offers: drag orbits, wheel dollies. The
    // work per frame is a software re-raster rather than a GPU draw, which at
    // a viewer's size is a few milliseconds for the meshes this renderer
    // accepts at all.
    switch (event.type) {
        case UCEventType::MouseDown:
            if (event.button == UCMouseButton::Left) {
                dragging_ = true;
                lastMouseX_ = event.pointer.x;
                lastMouseY_ = event.pointer.y;
                return true;
            }
            break;
        case UCEventType::MouseUp:
            if (event.button == UCMouseButton::Left) {
                dragging_ = false;
                return true;
            }
            break;
        case UCEventType::MouseMove:
            if (dragging_) {
                const int dx = event.pointer.x - lastMouseX_;
                const int dy = event.pointer.y - lastMouseY_;
                lastMouseX_ = event.pointer.x;
                lastMouseY_ = event.pointer.y;
                ModelViewPose next = pose_;
                next.yaw += dx * 0.01f;
                next.pitch += dy * 0.01f;
                SetViewPose(next);
                return true;
            }
            break;
        case UCEventType::MouseWheel: {
            ModelViewPose next = pose_;
            next.distance *= (event.wheelDelta > 0) ? 0.9f : 1.1f;
            SetViewPose(next);
            return true;
        }
        default:
            break;
    }
    return UltraCanvasUIElement::OnEvent(event);
}

bool UltraCanvasSTLElement::SaveToFile(const std::string& filePath, STLFormat format,
                                       std::string* outError) const {
    return UltraCanvasSTLLoader::Save(filePath, mesh_, format, outError);
}

void UltraCanvasSTLElement::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    if (!ctx) return;
    Rect2Df b = GetBounds();
    Rect2Dd box{b.x, b.y, b.width, b.height};

    ctx->SetFillPaint(Color(30, 33, 40, 255));
    ctx->FillRectangle(box);

    const int w = static_cast<int>(std::lround(b.width));
    const int h = static_cast<int>(std::lround(b.height));

    // Rasterize once per (size, pose): the cache is dropped by SetViewPose, so
    // a view that has not moved is not drawn twice.
    if (w > 0 && h > 0 && (!rendered_ || w != renderedWidth_ || h != renderedHeight_)) {
        rendered_ = RenderMeshPixmap(mesh_, w, h, pose_, modelColor_);
        renderedWidth_ = w;
        renderedHeight_ = h;
    }

    if (rendered_) {
        // The rasterizer already framed the model in a buffer of exactly this
        // size, so it is drawn 1:1 rather than fitted - fitting would rescale
        // a picture that is already the right shape.
        ctx->DrawPixmap(*rendered_, box, ImageFitMode::Fill);
        return;
    }

    // No mesh, a degenerate one, or a mesh over the preview cap. Say which -
    // "nothing to draw" and "too big to draw" are different answers, and a
    // blank rectangle tells the reader neither.
    ctx->SetFillPaint(Color(220, 220, 225, 255));
    ctx->SetFontSize(13);
    std::string label;
    if (mesh_.Empty()) {
        label = "3D model: (no mesh loaded)";
    } else if (mesh_.TriangleCount() > kModelPreviewTriangleCap) {
        label = "3D model: " + std::to_string(mesh_.TriangleCount()) +
                " triangles — too large to preview";
    } else {
        label = "3D model: " + (mesh_.name.empty() ? std::string("model") : mesh_.name) +
                " — " + std::to_string(mesh_.TriangleCount()) +
                " triangles, no usable bounds";
    }
    ctx->DrawText(label, Point2Dd{b.x + 10.0, b.y + 22.0});
}

#endif // ULTRACANVAS_ENABLE_GL

} // namespace UltraCanvas
