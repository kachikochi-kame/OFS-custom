#include "OFS_3DPreviewScene.h"
#include "OFS_GL.h"

#include "glm/glm.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"

#include <cmath>
#include <vector>

static constexpr float K_PI = 3.14159265358979323846f;

void OFS_3DPreviewPose::SetAxis(OFS_3DPreviewAxisKind kind, float n) noexcept
{
    switch (kind) {
        case OFS_3DPreviewAxisKind::Main:  mainY  = (n - 0.5f) * 2.0f;                  break;
        case OFS_3DPreviewAxisKind::Surge: surgeZ = (n - 0.5f) * 1.5f;                  break; // Surge = depth (Z axis)
        case OFS_3DPreviewAxisKind::Sway:  swayX  = (0.5f - n) * 1.0f;                  break; // Sway = left-right (X axis)
        case OFS_3DPreviewAxisKind::Pitch: pitchA = (0.5f - n) * (K_PI / 2.0f);         break;
        case OFS_3DPreviewAxisKind::Roll:  rollA  = (0.5f - n) * (K_PI / 2.0f);         break;
        case OFS_3DPreviewAxisKind::Twist: twistA = (n - 0.5f) * K_PI * 4.0f / 3.0f;    break;
    }
}

// Flat-color shader used for wireframe lines
static uint32_t compileFlatShader() noexcept
{
    static const char* vtxSrc = "#version 330 core\n"
        "layout (location = 0) in vec3 aPos;\n"
        "uniform mat4 mvp;\n"
        "void main() { gl_Position = mvp * vec4(aPos, 1.0); }\n";
    static const char* frgSrc = "#version 330 core\n"
        "uniform vec4 uColor;\n"
        "out vec4 FragColor;\n"
        "void main() { FragColor = uColor; }\n";

    auto compile = [](GLenum type, const char* src) -> GLuint {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, vtxSrc);
    GLuint fs = compile(GL_FRAGMENT_SHADER, frgSrc);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

bool OFS_3DPreviewScene::Init() noexcept
{
    if (glInitialized) return true;

    shader = std::make_unique<LightingShader>();
    flatProg = compileFlatShader();

    buildCylinder();
    buildBox();
    buildBoundsFrame();

    glInitialized = true;
    return true;
}

void OFS_3DPreviewScene::Shutdown() noexcept
{
    if (!glInitialized) return;

    if (fbo)      { glDeleteFramebuffers(1, &fbo);       fbo = 0; }
    if (colorTex) { glDeleteTextures(1, &colorTex);       colorTex = 0; }
    if (depthRbo) { glDeleteRenderbuffers(1, &depthRbo); depthRbo = 0; }
    if (cylVao)   { glDeleteVertexArrays(1, &cylVao);    cylVao = 0; }
    if (cylVbo)   { glDeleteBuffers(1, &cylVbo);          cylVbo = 0; }
    if (boxVao)   { glDeleteVertexArrays(1, &boxVao);    boxVao = 0; }
    if (boxVbo)   { glDeleteBuffers(1, &boxVbo);          boxVbo = 0; }
    if (frameVao) { glDeleteVertexArrays(1, &frameVao);  frameVao = 0; }
    if (frameVbo) { glDeleteBuffers(1, &frameVbo);        frameVbo = 0; }
    if (flatProg) { glDeleteProgram(flatProg);            flatProg = 0; }
    shader.reset();
    fbWidth = fbHeight = 0;
    glInitialized = false;
}

// Cylinder: radius=0.5, height=1.75, 32 segments, Y-axis aligned, centered at origin.
// Matching OFS_Simulator3D spec.
void OFS_3DPreviewScene::buildCylinder() noexcept
{
    const float r  = 0.5f;
    const float h  = 1.75f;
    const float hh = h * 0.5f;
    const int   N  = 32;

    // 8 triangles per segment (2 side + 1 top + 1 bottom) × 3 vertices × 6 floats
    std::vector<float> verts;
    verts.reserve(N * 4 * 3 * 6);

    auto push = [&](float x, float y, float z, float nx, float ny, float nz) {
        verts.push_back(x);  verts.push_back(y);  verts.push_back(z);
        verts.push_back(nx); verts.push_back(ny); verts.push_back(nz);
    };

    for (int i = 0; i < N; i++) {
        float a1 = 2.0f * K_PI * i       / N;
        float a2 = 2.0f * K_PI * (i + 1) / N;
        float c1 = cosf(a1), s1 = sinf(a1);
        float c2 = cosf(a2), s2 = sinf(a2);

        // Side quad — smooth outward normals
        push(r*c1, +hh, r*s1,  c1, 0, s1);
        push(r*c1, -hh, r*s1,  c1, 0, s1);
        push(r*c2, +hh, r*s2,  c2, 0, s2);

        push(r*c1, -hh, r*s1,  c1, 0, s1);
        push(r*c2, -hh, r*s2,  c2, 0, s2);
        push(r*c2, +hh, r*s2,  c2, 0, s2);

        // Top cap
        push(0, +hh, 0,         0, 1, 0);
        push(r*c1, +hh, r*s1,  0, 1, 0);
        push(r*c2, +hh, r*s2,  0, 1, 0);

        // Bottom cap (reversed winding)
        push(0, -hh, 0,         0, -1, 0);
        push(r*c2, -hh, r*s2,  0, -1, 0);
        push(r*c1, -hh, r*s1,  0, -1, 0);
    }

    cylVertCount = (int)(verts.size() / 6);

    glGenVertexArrays(1, &cylVao);
    glGenBuffers(1, &cylVbo);
    glBindVertexArray(cylVao);
    glBindBuffer(GL_ARRAY_BUFFER, cylVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(float)), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * (GLsizei)sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * (GLsizei)sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// Twist indicator box: square block (0.25×0.25×0.25) centered at origin.
// Placed at local X = ±0.6 (red=left, blue=right).
void OFS_3DPreviewScene::buildBox() noexcept
{
    const float s = 0.125f;
    static const float v[36][6] = {
        {-s,-s,+s, 0,0,1}, {+s,-s,+s, 0,0,1}, {+s,+s,+s, 0,0,1},
        {-s,-s,+s, 0,0,1}, {+s,+s,+s, 0,0,1}, {-s,+s,+s, 0,0,1},
        {+s,-s,-s, 0,0,-1}, {-s,-s,-s, 0,0,-1}, {-s,+s,-s, 0,0,-1},
        {+s,-s,-s, 0,0,-1}, {-s,+s,-s, 0,0,-1}, {+s,+s,-s, 0,0,-1},
        {-s,-s,-s, -1,0,0}, {-s,-s,+s, -1,0,0}, {-s,+s,+s, -1,0,0},
        {-s,-s,-s, -1,0,0}, {-s,+s,+s, -1,0,0}, {-s,+s,-s, -1,0,0},
        {+s,-s,+s, 1,0,0}, {+s,-s,-s, 1,0,0}, {+s,+s,-s, 1,0,0},
        {+s,-s,+s, 1,0,0}, {+s,+s,-s, 1,0,0}, {+s,+s,+s, 1,0,0},
        {-s,+s,+s, 0,1,0}, {+s,+s,+s, 0,1,0}, {+s,+s,-s, 0,1,0},
        {-s,+s,+s, 0,1,0}, {+s,+s,-s, 0,1,0}, {-s,+s,-s, 0,1,0},
        {-s,-s,-s, 0,-1,0}, {+s,-s,-s, 0,-1,0}, {+s,-s,+s, 0,-1,0},
        {-s,-s,-s, 0,-1,0}, {+s,-s,+s, 0,-1,0}, {-s,-s,+s, 0,-1,0},
    };
    boxVertCount = 36;

    glGenVertexArrays(1, &boxVao);
    glGenBuffers(1, &boxVbo);
    glBindVertexArray(boxVao);
    glBindBuffer(GL_ARRAY_BUFFER, boxVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * (GLsizei)sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * (GLsizei)sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

// Wireframe rectangle showing the full travel range in world space.
// Width = cylinder diameter (±0.5), Height = max Y extent at 0% and 100% stroke (±1.875).
void OFS_3DPreviewScene::buildBoundsFrame() noexcept
{
    const float xMax =  1.0f;
    const float xMin = -1.0f;
    const float yMax =  1.875f;
    const float yMin = -1.875f;

    // GL_LINES: each pair is one segment
    static const float verts[] = {
        // Outer rectangle (4 edges)
        xMin, yMin, 0.f,   xMax, yMin, 0.f,  // bottom
        xMax, yMin, 0.f,   xMax, yMax, 0.f,  // right
        xMax, yMax, 0.f,   xMin, yMax, 0.f,  // top
        xMin, yMax, 0.f,   xMin, yMin, 0.f,  // left
        // Center-line at y=0 (neutral position)
        xMin, 0.f, 0.f,    xMax, 0.f, 0.f,
    };

    glGenVertexArrays(1, &frameVao);
    glGenBuffers(1, &frameVbo);
    glBindVertexArray(frameVao);
    glBindBuffer(GL_ARRAY_BUFFER, frameVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * (GLsizei)sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

void OFS_3DPreviewScene::ensureFBO(int w, int h) noexcept
{
    if (fbWidth == w && fbHeight == h && fbo) return;
    fbWidth = w;
    fbHeight = h;

    if (fbo) {
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &colorTex);
        glDeleteRenderbuffers(1, &depthRbo);
        fbo = colorTex = depthRbo = 0;
    }

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &colorTex);
    glBindTexture(GL_TEXTURE_2D, colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);

    glGenRenderbuffers(1, &depthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

uint32_t OFS_3DPreviewScene::Render(int w, int h, const OFS_3DPreviewPose& pose, bool showBoundsFrame) noexcept
{
    ensureFBO(w, h);

    // Save GL state
    GLint  prevFbo;  glGetIntegerv(GL_FRAMEBUFFER_BINDING,  &prevFbo);
    GLint  prevVp[4]; glGetIntegerv(GL_VIEWPORT,             prevVp);
    GLint  prevProg; glGetIntegerv(GL_CURRENT_PROGRAM,      &prevProg);
    GLint  prevVao;  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVao);
    GLboolean prevDepth = glIsEnabled(GL_DEPTH_TEST);
    GLboolean prevCull  = glIsEnabled(GL_CULL_FACE);

    // Bind FBO and set up state
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0.102f, 0.102f, 0.180f, 1.0f); // dark navy #1a1a2e
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Camera — perspective so Surge (Z axis) reads as depth (size change toward/away viewer)
    float aspect = (float)w / (float)h;
    auto proj = glm::perspective(glm::radians(46.0f), aspect, 0.1f, 100.0f);
    auto view = glm::lookAt(glm::vec3(0.0f, 0.0f, 5.0f),
                            glm::vec3(0.0f, -0.15f, 0.0f),
                            glm::vec3(0.0f, 1.0f, 0.0f));

    // Model matrix: T * RZ(roll) * RX(pitch) * RY(twist_local)
    // Surge = Z (depth/front-back), Sway = X (left-right), Main = Y (up-down)
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(pose.swayX, pose.mainY, pose.surgeZ));
    model = glm::rotate(model, pose.rollA,  glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::rotate(model, pose.pitchA, glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, pose.twistA, glm::vec3(0.0f, 1.0f, 0.0f));

    shader->Use();
    shader->ProjectionMtx(glm::value_ptr(proj));
    shader->ViewMtx(glm::value_ptr(view));

    float lightPos[3] = { 2.0f, 3.0f, 5.0f };
    float viewPos[3]  = { 1.2f, 1.2f, 4.5f };
    shader->LightPos(lightPos);
    shader->ViewPos(viewPos);

    // Cylinder — steel blue
    float cylColor[4] = { 0.35f, 0.55f, 0.80f, 1.0f };
    shader->ModelMtx(glm::value_ptr(model));
    shader->ObjectColor(cylColor);
    glBindVertexArray(cylVao);
    glDrawArrays(GL_TRIANGLES, 0, cylVertCount);

    // Twist indicator boxes — red=left, blue=right, offset along local X.
    // Drawn unconditionally: when there's no twist axis data, twistA is 0
    // (neutral/center), so the boxes just sit untwisted rather than disappearing.
    glBindVertexArray(boxVao);

    float redColor[4]  = { 0.9f, 0.1f, 0.1f, 1.0f };
    shader->ObjectColor(redColor);
    glm::mat4 boxL = glm::translate(model, glm::vec3(-0.6f, 0.0f, 0.0f));
    shader->ModelMtx(glm::value_ptr(boxL));
    glDrawArrays(GL_TRIANGLES, 0, boxVertCount);

    float blueColor[4] = { 0.1f, 0.4f, 0.9f, 1.0f };
    shader->ObjectColor(blueColor);
    glm::mat4 boxR = glm::translate(model, glm::vec3(+0.6f, 0.0f, 0.0f));
    shader->ModelMtx(glm::value_ptr(boxR));
    glDrawArrays(GL_TRIANGLES, 0, boxVertCount);

    // Bounds frame — thin wireframe in world space showing travel extents
    if (showBoundsFrame && flatProg && frameVao) {
        glm::mat4 mvp = proj * view; // no model transform: fixed in world space

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(flatProg);
        glUniformMatrix4fv(glGetUniformLocation(flatProg, "mvp"), 1, GL_FALSE, glm::value_ptr(mvp));

        // Outer rectangle (edges 0-7 = 4 lines) — white, semi-transparent
        float outerColor[4] = { 1.0f, 1.0f, 1.0f, 0.30f };
        glUniform4fv(glGetUniformLocation(flatProg, "uColor"), 1, outerColor);
        glBindVertexArray(frameVao);
        glDrawArrays(GL_LINES, 0, 8); // 4 edges × 2 verts

        // Center neutral line (vertices 8-9) — slightly dimmer
        float midColor[4] = { 1.0f, 1.0f, 1.0f, 0.15f };
        glUniform4fv(glGetUniformLocation(flatProg, "uColor"), 1, midColor);
        glDrawArrays(GL_LINES, 8, 2);

        glDisable(GL_BLEND);
    }

    // Restore GL state
    glBindVertexArray(prevVao);
    glUseProgram(prevProg);
    glBindFramebuffer(GL_FRAMEBUFFER, prevFbo);
    glViewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
    if (!prevDepth) glDisable(GL_DEPTH_TEST);
    if (prevCull)   glEnable(GL_CULL_FACE);

    return colorTex;
}
