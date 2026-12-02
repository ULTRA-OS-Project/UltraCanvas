// Apps/DemoApp/UltraCanvasGLModelsTab.cpp
// "3D Models" tab of the OpenGL showcase: loads complex meshes from disk into
// an UltraCanvasGLSurface and renders them with Phong lighting. The camera
// orbits with mouse drag and zooms with the wheel.
//
// Meshes arrive through UltraCanvasModelPreview.h - the framework seam the
// Filer and the media viewer use - so this tab shows every format the Models
// plugin reads rather than only the Wavefront OBJ its own parser handles. The
// demo's LoadOBJ stays as the fallback for a build with no Models plugin,
// where the seam answers for .stl and nothing else.
//
// For what each format actually carried - scene graph, materials, units,
// exact solids - see the "3D Model Formats" page in the same 3D section; this
// tab is about drawing the geometry, not about surveying the readers.
// Version: 1.1.0 - the shared page look (UltraCanvasDemoPageKit): the title spans the tab
//                  and wraps, the control panel is a column of labels and controls
//                  sized to their text; surfaces keep their absolute placement
// Last Modified: 2026-10-23
// Author: UltraCanvas Framework

#include "UltraCanvasDemo.h"
#include "UltraCanvasDemoPageKit.h"
#include "UltraCanvasGLDemoSupport.h"

#ifdef ULTRACANVAS_ENABLE_GL

#include "UltraCanvasGLSurface.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDemoScrollText.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
// Which formats this build can turn into geometry, and the call that does it.
// It brings UltraCanvas::Vec3 / Mat4 into scope alongside gldemo's own, so the
// four uses below are qualified rather than bare.
#include "UltraCanvasModelPreview.h"

#include <algorithm>
#include <memory>
#include <vector>
#include <string>

namespace UltraCanvas {

using namespace gldemo;

namespace {

// -------------------------------------------------------------- demo state
struct ModelEntry {
    std::string label;
    std::string file;       // relative to resources/media (empty = procedural)
    Color color;
};

struct ModelDemoState {
    std::vector<ModelEntry> catalog;
    std::vector<Mesh> meshes;        // CPU meshes, lazily loaded, parallel to catalog
    std::vector<bool> loaded;

    int currentIndex = 0;            // model shown
    int uploadedIndex = -1;          // model currently in the GPU buffer

    // Orbit camera
    float yaw = 0.6f;
    float pitch = 0.35f;
    float distance = 3.2f;

    bool autoRotate = true;
    float autoSpeed = 0.5f;
    bool wireframe = false;
    float spin = 0.0f;               // accumulated auto-rotation
};

struct ModelGLResources {
    GLuint program = 0;
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLint uModel = -1, uView = -1, uProj = -1, uNormalMat = -1;
    GLint uColor = -1, uLightDirA = -1, uLightDirB = -1, uCameraPos = -1;
    GLsizei indexCount = 0;
    bool ready = false;
};

const char* kModelVS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat3 uNormalMat;
out vec3 vWorldPos;
out vec3 vNormal;
void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos = world.xyz;
    vNormal = normalize(uNormalMat * aNormal);
    gl_Position = uProj * uView * world;
}
)";

const char* kModelFS = R"(#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
out vec4 FragColor;
uniform vec3 uColor;
uniform vec3 uLightDirA;
uniform vec3 uLightDirB;
uniform vec3 uCameraPos;
void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);

    vec3 La = normalize(uLightDirA);
    vec3 Lb = normalize(uLightDirB);

    float diffA = max(dot(N, La), 0.0);
    float diffB = max(dot(N, Lb), 0.0) * 0.4;

    vec3 Ha = normalize(La + V);
    float specA = pow(max(dot(N, Ha), 0.0), 48.0);

    vec3 ambient = uColor * 0.18;
    vec3 keyLight = vec3(1.0, 0.97, 0.9);
    vec3 fillLight = vec3(0.5, 0.6, 0.8);
    vec3 color = ambient
               + uColor * keyLight * diffA
               + uColor * fillLight * diffB
               + keyLight * specA * 0.6;

    // subtle rim light for shape readability
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    color += vec3(0.15, 0.18, 0.25) * rim;

    FragColor = vec4(color, 1.0);
}
)";

// GLSurface subclass that turns mouse drag into orbit and wheel into zoom.
class OrbitGLSurface : public UltraCanvasGLSurface {
public:
    OrbitGLSurface(const GLSurfaceConfig& cfg, const std::string& id,
                   float x, float y, float w, float h,
                   std::shared_ptr<ModelDemoState> state)
        : UltraCanvasGLSurface(cfg, id, x, y, w, h), state_(std::move(state)) {}

    // Takes keyboard focus so the maximized view receives the Escape key, which
    // the app delivers to the focused element.
    bool AcceptsFocus() const override { return true; }

    bool OnEvent(const UCEvent& event) override {
        switch (event.type) {
            case UCEventType::MouseDown:
                if (event.button == UCMouseButton::Left) {
                    dragging_ = true;
                    lastX_ = event.pointer.x;
                    lastY_ = event.pointer.y;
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
                    float dx = float(event.pointer.x - lastX_);
                    float dy = float(event.pointer.y - lastY_);
                    lastX_ = event.pointer.x;
                    lastY_ = event.pointer.y;
                    state_->yaw   += dx * 0.01f;
                    state_->pitch += dy * 0.01f;
                    const float lim = kPi * 0.49f;
                    state_->pitch = std::max(-lim, std::min(lim, state_->pitch));
                    RequestRender();
                    return true;
                }
                break;
            case UCEventType::MouseWheel: {
                float step = (event.wheelDelta > 0) ? 0.9f : 1.1f;
                state_->distance = std::max(1.6f, std::min(8.0f, state_->distance * step));
                RequestRender();
                return true;
            }
            default:
                break;
        }
        return UltraCanvasGLSurface::OnEvent(event);
    }

private:
    std::shared_ptr<ModelDemoState> state_;
    bool dragging_ = false;
    int lastX_ = 0, lastY_ = 0;
};

// The framework's Mesh3D as the interleaved buffer this tab uploads. Mesh3D
// keeps positions and normals in separate arrays; the vertex layout here is
// position(3) + normal(3) per vertex, so they are woven together once on load
// rather than on every frame.
//
// The file's own up axis is honoured here, as the framework's viewers do
// (ToViewerUp): this tab's camera has +Y on screen, so a Z-up file - the
// COLLADA aircraft, 3D Studio, STEP - would otherwise stand on its nose.
Mesh Mesh3DToDemoMesh(const Mesh3D& src) {
    Mesh out;
    const size_t vertexCount = src.positions.size();
    out.vertices.reserve(vertexCount * 6);
    UltraCanvas::Vec3 lo, hi;
    for (size_t i = 0; i < vertexCount; ++i) {
        const UltraCanvas::Vec3 p = UltraCanvas::ToViewerUp(src.positions[i], src.upAxis);
        if (i == 0) {
            lo = hi = p;
        } else {
            lo = UltraCanvas::Vec3(std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z));
            hi = UltraCanvas::Vec3(std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z));
        }
        // A reader that supplies no normals is normal, not an error: the
        // framing below only needs positions, and a zero normal shades black
        // rather than crashing. GenerateMissingNormals covers the readers that
        // go through the plugin; this is the belt for the ones that do not.
        const UltraCanvas::Vec3 n = i < src.normals.size()
                                            ? UltraCanvas::ToViewerUp(src.normals[i], src.upAxis)
                                            : UltraCanvas::Vec3(0.0f, 1.0f, 0.0f);
        out.vertices.insert(out.vertices.end(), {p.x, p.y, p.z, n.x, n.y, n.z});
    }
    out.indices = src.indices;
    // Bounds of the rotated positions, which NormalizeToUnit centres on.
    if (vertexCount > 0) {
        out.boundsMin = gldemo::Vec3(lo.x, lo.y, lo.z);
        out.boundsMax = gldemo::Vec3(hi.x, hi.y, hi.z);
    }
    return out;
}

// Load (and cache) the CPU mesh for the given catalog entry.
//
// The framework seam is asked first, so the tab draws whatever the Models
// plugin can read. LoadOBJ remains underneath it for the one case the seam
// cannot serve: a build with ULTRACANVAS_PLUGIN_MODELS=OFF, where the seam
// answers for .stl alone and the three procedural .obj files below would
// otherwise all fall back to a sphere.
const Mesh& EnsureMesh(const std::shared_ptr<ModelDemoState>& st, int index) {
    if (!st->loaded[index]) {
        Mesh mesh;
        const ModelEntry& e = st->catalog[index];
        bool ok = false;
        if (!e.file.empty()) {
            std::string path = NormalizePath(GetResourcesDir() + e.file);
            Mesh3D loaded;
            if (LoadModelPreviewMesh(path, loaded)) {
                mesh = Mesh3DToDemoMesh(loaded);
                ok = !mesh.indices.empty();
            }
            if (!ok) ok = LoadOBJ(path, mesh);
            // Every model is framed the same way regardless of the units it was
            // authored in - a STEP pin in millimetres and an aircraft in
            // arbitrary units both end up filling the same view.
            if (ok) mesh.NormalizeToUnit();
        }
        if (!ok) {
            mesh = MakeIcosphere(3);   // fallback so the tab is never empty
        }
        st->meshes[index] = std::move(mesh);
        st->loaded[index] = true;
    }
    return st->meshes[index];
}

void UploadMesh(ModelGLResources& gl, const Mesh& mesh) {
    glBindVertexArray(gl.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gl.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 mesh.vertices.size() * sizeof(float),
                 mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 mesh.indices.size() * sizeof(uint32_t),
                 mesh.indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    gl.indexCount = (GLsizei)mesh.indices.size();
}

} // namespace

namespace {

// The tab keeps absolute placement: the GL surface's bounds are where the
// maximize toggle restores it to. A text over it is placed at (left, top) and
// spans the tab less `right`, as tall as its wrapped lines, so a longer text
// (a translation) wraps instead of being cut at a fixed width.
void PlaceAcross(UltraCanvasUIElement& element, float left, float top, float right) {
    CSSLayout::Position position;
    position.left = CSSLayout::Dimension::Px(left);
    position.top = CSSLayout::Dimension::Px(top);
    position.right = CSSLayout::Dimension::Px(right);
    element.layoutItem.position = position;
    element.layoutItem.SetPositionType(CSSLayout::PositionType::AbsoluteUI);
}

std::shared_ptr<UltraCanvasLabel> MakeTabText(const std::string& id, const std::string& text,
                                              float fontSize, bool bold,
                                              const Color& color = DemoKit::BodyText()) {
    auto label = DemoKit::CreateText(id, text);
    label->SetFontSize(fontSize);
    if (bold) label->SetFontWeight(FontWeight::Bold);
    label->SetTextColor(DemoKit::ThemedInk(color));
    return label;
}

// The control panel keeps its place and size beside the surface; inside it
// is a column, so a label or button that grows pushes the rest down and the
// info text below takes what is left (and scrolls).
void MakePanelColumn(UltraCanvasContainer& panel) {
    panel.layout.SetFlexColumn().SetFlexGap(8)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
}

void AddFillingRest(const std::shared_ptr<UltraCanvasContainer>& column,
                    const std::shared_ptr<UltraCanvasUIElement>& element) {
    element->size.height = CSSLayout::Dimension::Auto();
    DemoKit::AddStretched(column, element);
    element->layoutItem.SetFlex(1, 1, CSSLayout::Dimension::Px(0));
}

// A button as wide as its text, at least the width it had.
std::shared_ptr<UltraCanvasButton> MakeTextButton(const std::string& id, const std::string& text,
                                                  float minWidth, float height) {
    auto button = std::make_shared<UltraCanvasButton>(id, 0.0f, 0.0f, 0.0f, height, text);
    CSSLayout::BoxConstraints limits;
    limits.minWidth = CSSLayout::Dimension::Px(minWidth);
    button->boxConstraints = limits;
    return button;
}

} // namespace

std::shared_ptr<UltraCanvasUIElement> CreateGLModelsTab() {
    auto root = std::make_shared<UltraCanvasContainer>("GLModelsTab", 0, 0, 1004, 692);

    auto title = MakeTabText("GLModelsTitle",
            Tr("Complex 3D Models — every format the framework reads, in the GL surface"),
            14, true, Color(40, 40, 120, 255));
    PlaceAcross(*title, 16, 8, 16);
    root->AddChild(title);

    auto state = std::make_shared<ModelDemoState>();
    // The three procedural OBJs this tab has always carried. Their triangle
    // counts are in the labels because they are generated to a known size.
    state->catalog = {
        {Tr("Torus Knot (11,520 tris)"), "media/3D/torusknot.obj", Color(230, 120, 60, 255)},
        {Tr("Spring Coil (9,216 tris)"), "media/3D/spring.obj",   Color(120, 200, 130, 255)},
        {Tr("Ico Sphere (1,280 tris)"),  "media/3D/icosphere.obj", Color(120, 160, 230, 255)},
    };

    // Small samples in other formats, added only where this build can actually
    // read them - COLLADA needs tinyxml2 and the FBX reader needs zlib, so both
    // are build options. Asking CanPreviewModelExtension keeps a dropdown entry
    // from promising a format and then showing the fallback sphere, and means a
    // format added to the plugin later appears here without editing this list
    // twice. Deliberately the small files: the same aircraft also ships as an
    // 18 MB .blend and a 6.9 MB VRML, which are no better to look at.
    struct FormatSample { std::string label; const char* file; Color color; };
    const FormatSample kFormatSamples[] = {
        {Tr("STEP — machined pin (B-rep, tessellated)"), "media/3D/STEP/Pin.step",
         Color(200, 200, 210, 255)},
        {Tr("MilkShape 3D — aircraft (.ms3d)"), "media/3D/MS3D/E-45-Aircraft.ms3d",
         Color(210, 170, 90, 255)},
        {Tr("COLLADA — aircraft (.dae)"), "media/3D/COLLADA/E-45-Aircraft.dae",
         Color(150, 190, 210, 255)},
        {Tr("3D Studio — aircraft (.3ds)"), "media/3D/3DS/E-45-Aircraft.3ds",
         Color(190, 150, 190, 255)},
    };
    for (const FormatSample& sample : kFormatSamples) {
        if (!CanPreviewModelExtension(sample.file)) continue;
        state->catalog.push_back({sample.label, sample.file, sample.color});
    }

    state->meshes.resize(state->catalog.size());
    state->loaded.assign(state->catalog.size(), false);

    auto glRes = std::make_shared<ModelGLResources>();

    GLSurfaceConfig cfg;
    cfg.glVersionMajor = 3; cfg.glVersionMinor = 3; cfg.coreProfile = true;
    cfg.depthBits = 24; cfg.samples = 4;   // MSAA for smooth model edges

    auto surface = std::make_shared<OrbitGLSurface>(cfg, "ModelViewer", 16, 40, 660, 560, state);
    surface->SetRenderMode(RenderMode::Continuous);

    surface->SetInitCallback([glRes, state]() {
        glRes->program = LinkProgram(kModelVS, kModelFS);
        if (!glRes->program) return;
        glRes->uModel     = glGetUniformLocation(glRes->program, "uModel");
        glRes->uView      = glGetUniformLocation(glRes->program, "uView");
        glRes->uProj      = glGetUniformLocation(glRes->program, "uProj");
        glRes->uNormalMat = glGetUniformLocation(glRes->program, "uNormalMat");
        glRes->uColor     = glGetUniformLocation(glRes->program, "uColor");
        glRes->uLightDirA = glGetUniformLocation(glRes->program, "uLightDirA");
        glRes->uLightDirB = glGetUniformLocation(glRes->program, "uLightDirB");
        glRes->uCameraPos = glGetUniformLocation(glRes->program, "uCameraPos");

        glGenVertexArrays(1, &glRes->vao);
        glGenBuffers(1, &glRes->vbo);
        glGenBuffers(1, &glRes->ebo);

        UploadMesh(*glRes, EnsureMesh(state, state->currentIndex));
        state->uploadedIndex = state->currentIndex;

        glEnable(GL_DEPTH_TEST);
        glRes->ready = true;
    });

    surface->SetRenderCallback([glRes, state](const RenderSurfaceInfo& info) {
        if (!glRes->ready) return;

        if (state->uploadedIndex != state->currentIndex) {
            UploadMesh(*glRes, EnsureMesh(state, state->currentIndex));
            state->uploadedIndex = state->currentIndex;
        }

        glClearColor(0.07f, 0.08f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (state->autoRotate)
            state->spin += float(info.deltaTime) * state->autoSpeed;

        float aspect = info.height > 0 ? float(info.width) / float(info.height) : 1.0f;
        gldemo::Mat4 proj = Perspective(45.0f * kPi / 180.0f, aspect, 0.05f, 100.0f);

        // Orbit camera position from yaw/pitch/distance
        float cp = std::cos(state->pitch), sp = std::sin(state->pitch);
        float cy = std::cos(state->yaw), sy = std::sin(state->yaw);
        gldemo::Vec3 eye{state->distance * cp * sy,
                         state->distance * sp,
                         state->distance * cp * cy};
        gldemo::Mat4 view = LookAt(eye, {0, 0, 0}, {0, 1, 0});
        gldemo::Mat4 model = RotateY(state->spin);

        // Lighting is done in world space, so the normal matrix uses model only.
        auto nrmModel = NormalMatrix(model);

        glUseProgram(glRes->program);
        glUniformMatrix4fv(glRes->uModel, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(glRes->uView,  1, GL_FALSE, view.m);
        glUniformMatrix4fv(glRes->uProj,  1, GL_FALSE, proj.m);
        glUniformMatrix3fv(glRes->uNormalMat, 1, GL_FALSE, nrmModel.data());

        const Color& c = state->catalog[state->currentIndex].color;
        glUniform3f(glRes->uColor, c.r / 255.0f, c.g / 255.0f, c.b / 255.0f);
        glUniform3f(glRes->uLightDirA, 0.5f, 0.8f, 0.6f);
        glUniform3f(glRes->uLightDirB, -0.6f, 0.3f, -0.5f);
        glUniform3f(glRes->uCameraPos, eye.x, eye.y, eye.z);

        // OpenGL ES has no polygon mode, so on Android and iOS the model is drawn
        // filled whatever the Wireframe toggle says.
#ifndef UC_GLDEMO_GLES
        glPolygonMode(GL_FRONT_AND_BACK, state->wireframe ? GL_LINE : GL_FILL);
#endif
        glBindVertexArray(glRes->vao);
        glDrawElements(GL_TRIANGLES, glRes->indexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
#ifndef UC_GLDEMO_GLES
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif
        glUseProgram(0);
    });

    surface->SetCleanupCallback([glRes]() {
        if (glRes->ebo) glDeleteBuffers(1, &glRes->ebo);
        if (glRes->vbo) glDeleteBuffers(1, &glRes->vbo);
        if (glRes->vao) glDeleteVertexArrays(1, &glRes->vao);
        if (glRes->program) glDeleteProgram(glRes->program);
        *glRes = ModelGLResources{};
    });

    root->AddChild(surface);

    // ---------------------------------------------------------- control panel
    // Same column geometry as the other showcase tabs: the canvas ends at x=676
    // and the panel runs from 690 to 1000 inside the 1004px tab content area.
    auto panel = std::make_shared<UltraCanvasContainer>("ModelControls", 690, 40, 310, 560);
    panel->SetBackgroundColor(DemoKit::Themed(Color(246, 246, 248, 255)));
    panel->SetBorders(1.0f);
    panel->SetPadding(10.0f);
    MakePanelColumn(*panel);

    DemoKit::Add(panel, MakeTabText("ModelCtrlTitle", Tr("Model"), 13, true));

    auto modelDrop = std::make_shared<UltraCanvasDropdown>("ModelDropdown", 0, 0, 270, 28);
    for (const auto& e : state->catalog) modelDrop->AddItem(e.label);
    modelDrop->SetSelectedIndex(0, false);
    modelDrop->onSelectionChanged = [state, surface](int idx, const DropdownItem&) {
        if (idx >= 0 && idx < (int)state->catalog.size()) {
            state->currentIndex = idx;
            surface->RequestRender();
        }
    };
    DemoKit::AddStretched(panel, modelDrop);

    // The two toggles side by side; the second wraps under the first when
    // their texts no longer fit the panel's width.
    auto buttonRow = DemoKit::AddRow(panel, "ModelButtons", 10);
    auto rotBtn = MakeTextButton("AutoRotateBtn", Tr("Pause Spin"), 130, 30);
    rotBtn->onClick = [rotBtn = rotBtn.get(), state]() {
        state->autoRotate = !state->autoRotate;
        rotBtn->SetText(state->autoRotate ? Tr("Pause Spin") : Tr("Resume Spin"));
    };
    DemoKit::Add(buttonRow, rotBtn);

    auto wireBtn = MakeTextButton("WireframeBtn", Tr("Wireframe"), 130, 30);
    wireBtn->onClick = [wireBtn = wireBtn.get(), state, surface]() {
        state->wireframe = !state->wireframe;
        wireBtn->SetText(state->wireframe ? Tr("Solid") : Tr("Wireframe"));
        surface->RequestRender();
    };
    DemoKit::Add(buttonRow, wireBtn);

    DemoKit::Add(panel, MakeTabText("SpinSpeedLabel", Tr("Spin Speed"), 11, false));

    auto speedSlider = std::make_shared<UltraCanvasSlider>("SpinSpeedSlider", 0, 0, 270, 24);
    speedSlider->SetRange(0.0f, 2.5f);
    speedSlider->SetValue(state->autoSpeed);
    speedSlider->onValueChanged = [state](float v) { state->autoSpeed = v; };
    DemoKit::AddStretched(panel, speedSlider);

    // Scrolled: this note is longer than the room the panel has left for it,
    // and the lines it used to lose off the bottom are the ones pointing at
    // the 3D Model Formats page and the maximize control.
    auto info = demoui::MakeScrollingText("ModelInfo", 0, 0, 270, 360, 11.0f,
                                          Color(60, 60, 60, 255));
    info.SetText(Tr(
        "Real meshes are streamed from\n"
        "media/3D/ into the GL surface\n"
        "and shaded with a two-light Phong\n"
        "model plus a rim term.\n\n"
        "Interaction:\n"
        "• Drag with the mouse to orbit\n"
        "• Mouse wheel to zoom\n"
        "• Dropdown switches the model\n"
        "• 4x MSAA smooths the silhouette\n\n"
        "Loading goes through the framework\n"
        "seam (UltraCanvasModelPreview.h), so\n"
        "the list holds whatever the Models\n"
        "plugin reads - a STEP solid arrives\n"
        "tessellated, having had no triangles\n"
        "in the file at all. Every model is\n"
        "normalised to a unit sphere, so the\n"
        "units it was authored in do not\n"
        "change the framing.\n\n"
        "See 3D Graphics > 3D Model Formats\n"
        "for what each file actually carried.\n\n"
        "Click the icon in the canvas corner or\n"
        "double-click the canvas to maximize it;\n"
        "Esc or another double-click restores.")
    );
    AddFillingRest(panel, info.View);

    root->AddChild(panel);

    // ---------------------------------------------------- maximize / zoom view
    // Adds the maximize icon over the canvas's top-right corner and wires the
    // button / double-click / Esc toggle that grows the canvas over the whole
    // tab, hiding the title and the control panel. Orbiting keeps working while
    // maximized: OrbitGLSurface handles the drag and wheel itself and only lets
    // the double-click and Esc through to the zoom callback.
    AddMaximizeControl(root, surface, {title.get(), panel.get()}, "ModelZoomBtn");

    return root;
}

} // namespace UltraCanvas

#endif // ULTRACANVAS_ENABLE_GL
