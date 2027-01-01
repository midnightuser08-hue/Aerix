#define NS_PRIVATE_IMPLEMENTATION
#define CA_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#include "../ThirdParty/metal-cpp/SingleHeader/Metal.hpp"

#include "Renderer.hpp"
#include "Geometry.hpp"
#include "../ios/PlatformBridge.h"
#include <cmath>
#include <map>

// ------------------------------------------------------------------------------------------
// MSL-шейдеры. Компилируются во время выполнения (newLibrary(source:)), поэтому не нужен
// отдельный шаг сборки .metal -> .metallib и проект остаётся "просто C++-файлы".
// ------------------------------------------------------------------------------------------
static const char* kShaderSource = R"MSL(
#include <metal_stdlib>
using namespace metal;

// float3/float3x3 в constant-буфере выравниваются как float4 — чтобы не гадать
// с паддингом, нормаль-матрица идёт тремя float4-колонками (w не используется).
struct Uniforms { float4x4 mvp; float4 n0; float4 n1; float4 n2; float4 lightDir; float4 tint; };

struct CrystalIn  { float3 position [[attribute(0)]]; float3 normal [[attribute(1)]]; };
struct CrystalOut { float4 position [[position]]; float3 normal; };

vertex CrystalOut vertex_crystal(CrystalIn in [[stage_in]], constant Uniforms& u [[buffer(1)]]) {
    CrystalOut out;
    out.position = u.mvp * float4(in.position, 1.0);
    float3x3 normalMatrix(u.n0.xyz, u.n1.xyz, u.n2.xyz);
    out.normal = normalMatrix * in.normal;
    return out;
}

fragment float4 fragment_crystal(CrystalOut in [[stage_in]], constant Uniforms& u [[buffer(1)]]) {
    float3 n = normalize(in.normal);
    bool front = n.z > 0.0;
    float shine = pow(max(dot(n, u.lightDir), 0.0), 3.0);
    float3 base = u.tint.rgb * (front ? (0.22 + 0.5 * shine) : 0.10);
    float3 color = base + float3(1.0) * (front ? 0.5 * shine : 0.0);
    float alpha = front ? 0.95 : 0.35;
    return float4(color, alpha);
}

// Полноэкранный фон: мягкое цветное свечение + полосы дождя. Время анимирует обе.
struct BGOut { float4 position [[position]]; float2 uv; };

vertex BGOut vertex_fullscreen(uint vid [[vertex_id]]) {
    float2 p[3] = { float2(-1,-1), float2(3,-1), float2(-1,3) };
    BGOut out;
    out.position = float4(p[vid], 0, 1);
    out.uv = (p[vid] + 1.0) * 0.5;
    return out;
}

fragment float4 fragment_background(BGOut in [[stage_in]], constant float2& time_aspect [[buffer(0)]]) {
    float t = time_aspect.x, aspect = time_aspect.y;
    float2 uv = in.uv; uv.x *= aspect;
    float3 color = float3(0.0);
    float3 glowColors[2] = { float3(0.36, 0.77, 1.0), float3(0.29, 0.0, 0.51) };
    for (int i = 0; i < 2; i++) {
        float phase = t * 0.15 + float(i) * 3.14159;
        float2 c = float2(0.5 * aspect + 0.4 * aspect * cos(phase), 0.5 + 0.3 * sin(phase));
        float d = length(uv - c);
        color += glowColors[i] * smoothstep(0.85, 0.0, d) * 0.28;
    }
    float rain = 0.0;
    for (int i = 0; i < 40; i++) {
        float fi = float(i);
        float x = fract(fi * 0.618 + 0.03 * sin(fi)) * aspect;
        float speed = 0.55 + fract(fi * 0.137) * 0.25;
        float y = fract(t * speed * 0.2 + fi * 0.13);
        float dx = abs(uv.x - x);
        float dy = fract(uv.y - y + 1.0);
        if (dx < 0.0009 && dy < 0.05) rain += (1.0 - dy / 0.05) * 0.12;
    }
    color += rain;
    return float4(color, 1.0);
}

// UI: прямоугольники пикселями экрана -> clip space.
struct UIIn  { float2 pos [[attribute(0)]]; float2 uv [[attribute(1)]]; };
struct UIOut { float4 position [[position]]; float2 uv; float2 size; };

vertex UIOut vertex_ui(UIIn in [[stage_in]], constant float2& screenSize [[buffer(1)]],
                       constant float4& rect [[buffer(2)]]) {
    UIOut out;
    float2 pixel = rect.xy + in.pos * rect.zw;
    float2 clip = (pixel / screenSize) * 2.0 - 1.0;
    out.position = float4(clip.x, -clip.y, 0, 1);
    out.uv = in.uv;
    out.size = rect.zw;
    return out;
}

// Glass-панель: приближение Liquid Glass без реального backdrop-blur —
// скруглённый прямоугольник (SDF), полупрозрачная заливка + диагональный блик.
fragment float4 fragment_glass(UIOut in [[stage_in]], constant float4& tint [[buffer(0)]],
                                constant float& radius [[buffer(3)]]) {
    float2 p = (in.uv - 0.5) * in.size;
    float2 half_ = in.size * 0.5 - radius;
    float2 d = abs(p) - half_;
    float dist = length(max(d, 0.0)) - radius;
    float alpha = 1.0 - smoothstep(-1.0, 1.0, dist);
    float diag = clamp(0.5 + 0.5 * (in.uv.x - in.uv.y), 0.0, 1.0);
    float3 color = tint.rgb + float3(1.0) * diag * 0.12;
    return float4(color, tint.a * alpha);
}

fragment float4 fragment_glyph(UIOut in [[stage_in]], texture2d<float> tex [[texture(0)]],
                                constant float4& color [[buffer(0)]]) {
    constexpr sampler s(address::clamp_to_edge, filter::linear);
    float a = tex.sample(s, in.uv).a;
    return float4(color.rgb, color.a * a);
}
)MSL";

struct Renderer::Impl {
    MTL::Device* device = nullptr;
    CA::MetalLayer* layer = nullptr;
    MTL::CommandQueue* queue = nullptr;
    MTL::Library* library = nullptr;

    MTL::RenderPipelineState* pipeCrystal = nullptr;
    MTL::RenderPipelineState* pipeBackground = nullptr;
    MTL::RenderPipelineState* pipeGlass = nullptr;
    MTL::RenderPipelineState* pipeGlyph = nullptr;

    MTL::Buffer* crystalBuffer = nullptr;
    NS::UInteger crystalVertexCount = 0;

    CA::MetalDrawable* drawable = nullptr;
    MTL::CommandBuffer* cmd = nullptr;
    MTL::RenderCommandEncoder* encoder = nullptr;

    float screenW = 390, screenH = 844, scale = 3;

    struct GlyphTex { MTL::Texture* tex; float w, h; };
    std::map<std::string, GlyphTex> glyphCache;

    MTL::RenderPipelineState* makePipeline(const char* vsName, const char* fsName, bool blend) {
        NS::Error* error = nullptr;
        auto* vs = library->newFunction(NS::String::string(vsName, NS::UTF8StringEncoding));
        auto* fs = library->newFunction(NS::String::string(fsName, NS::UTF8StringEncoding));
        auto* desc = MTL::RenderPipelineDescriptor::alloc()->init();
        desc->setVertexFunction(vs);
        desc->setFragmentFunction(fs);
        auto* att = desc->colorAttachments()->object(0);
        att->setPixelFormat(MTL::PixelFormatBGRA8Unorm);
        if (blend) {
            att->setBlendingEnabled(true);
            att->setSourceRGBBlendFactor(MTL::BlendFactorSourceAlpha);
            att->setDestinationRGBBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
            att->setSourceAlphaBlendFactor(MTL::BlendFactorSourceAlpha);
            att->setDestinationAlphaBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
        }
        auto* vdesc = MTL::VertexDescriptor::alloc()->init();
        vdesc->attributes()->object(0)->setFormat(MTL::VertexFormatFloat2);
        vdesc->attributes()->object(0)->setOffset(0);
        vdesc->attributes()->object(0)->setBufferIndex(0);
        vdesc->attributes()->object(1)->setFormat(MTL::VertexFormatFloat2);
        vdesc->attributes()->object(1)->setOffset(sizeof(float) * 2);
        vdesc->attributes()->object(1)->setBufferIndex(0);
        vdesc->layouts()->object(0)->setStride(sizeof(float) * 4);
        if (std::string(vsName) == "vertex_ui") desc->setVertexDescriptor(vdesc);
        auto* pso = device->newRenderPipelineState(desc, &error);
        vdesc->release(); desc->release(); vs->release(); fs->release();
        return pso;
    }
};

Renderer::Renderer() : impl(new Impl) {}
Renderer::~Renderer() = default;

void Renderer::init(MTL::Device* device, CA::MetalLayer* layer) {
    impl->device = device;
    impl->layer = layer;
    impl->queue = device->newCommandQueue();

    NS::Error* error = nullptr;
    impl->library = device->newLibrary(NS::String::string(kShaderSource, NS::UTF8StringEncoding), nullptr, &error);

    // Дескриптор вершин кристалла: float3 position + float3 normal.
    auto* crystalVDesc = MTL::VertexDescriptor::alloc()->init();
    crystalVDesc->attributes()->object(0)->setFormat(MTL::VertexFormatFloat3);
    crystalVDesc->attributes()->object(0)->setOffset(0);
    crystalVDesc->attributes()->object(0)->setBufferIndex(0);
    crystalVDesc->attributes()->object(1)->setFormat(MTL::VertexFormatFloat3);
    crystalVDesc->attributes()->object(1)->setOffset(sizeof(float) * 3);
    crystalVDesc->attributes()->object(1)->setBufferIndex(0);
    crystalVDesc->layouts()->object(0)->setStride(sizeof(float) * 6);

    auto* cDesc = MTL::RenderPipelineDescriptor::alloc()->init();
    cDesc->setVertexFunction(impl->library->newFunction(NS::String::string("vertex_crystal", NS::UTF8StringEncoding)));
    cDesc->setFragmentFunction(impl->library->newFunction(NS::String::string("fragment_crystal", NS::UTF8StringEncoding)));
    cDesc->setVertexDescriptor(crystalVDesc);
    auto* cAtt = cDesc->colorAttachments()->object(0);
    cAtt->setPixelFormat(MTL::PixelFormatBGRA8Unorm);
    cAtt->setBlendingEnabled(true);
    cAtt->setSourceRGBBlendFactor(MTL::BlendFactorSourceAlpha);
    cAtt->setDestinationRGBBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
    impl->pipeCrystal = impl->device->newRenderPipelineState(cDesc, &error);
    cDesc->release(); crystalVDesc->release();

    impl->pipeBackground = impl->makePipeline("vertex_fullscreen", "fragment_background", false);
    impl->pipeGlass = impl->makePipeline("vertex_ui", "fragment_glass", true);
    impl->pipeGlyph = impl->makePipeline("vertex_ui", "fragment_glyph", true);

    auto mesh = Geometry::crystal();
    impl->crystalVertexCount = mesh.size();
    impl->crystalBuffer = impl->device->newBuffer(mesh.data(), mesh.size() * sizeof(CrystalVertex),
                                                   MTL::ResourceStorageModeShared);
}

void Renderer::resize(float w, float h, float scale) {
    impl->screenW = w; impl->screenH = h; impl->scale = scale;
    impl->layer->setDrawableSize(CGSizeMake(w * scale, h * scale));
}

void Renderer::beginFrame(double) {
    impl->drawable = impl->layer->nextDrawable();
    if (!impl->drawable) return;
    auto* pass = MTL::RenderPassDescriptor::renderPassDescriptor();
    auto* att = pass->colorAttachments()->object(0);
    att->setTexture(impl->drawable->texture());
    att->setLoadAction(MTL::LoadActionClear);
    att->setClearColor(MTL::ClearColor(0, 0, 0, 1));
    att->setStoreAction(MTL::StoreActionStore);

    impl->cmd = impl->queue->commandBuffer();
    impl->encoder = impl->cmd->renderCommandEncoder(pass);
    impl->encoder->setViewport({0, 0, double(impl->screenW * impl->scale), double(impl->screenH * impl->scale), 0, 1});
}

void Renderer::endFrame() {
    if (!impl->drawable) return;
    impl->encoder->endEncoding();
    impl->cmd->presentDrawable(impl->drawable);
    impl->cmd->commit();
    impl->drawable = nullptr;
}

void Renderer::drawBackground(double time) {
    if (!impl->drawable) return;
    impl->encoder->setRenderPipelineState(impl->pipeBackground);
    float ta[2] = {float(time), impl->screenW / impl->screenH};
    impl->encoder->setFragmentBytes(ta, sizeof(ta), 0);
    impl->encoder->drawPrimitives(MTL::PrimitiveTypeTriangle, 0, 3);
}

void Renderer::drawCrystal(double time, float dragX, float dragY, float bob) {
    if (!impl->drawable) return;
    float aspect = impl->screenW / impl->screenH;
    Mat4 proj = Mat4::perspective(0.9f, aspect, 0.1f, 20.0f);
    Mat4 view = Mat4::translate(0, 0, -5.0f - bob * 0.3f);
    Mat4 yaw = Mat4::rotateY(float(time) * 0.55f + dragX * 0.012f);
    Mat4 pitch = Mat4::rotateX(0.28f + std::sin(time * 0.7) * 0.12f + dragY * 0.006f);
    Mat4 roll = Mat4::rotateZ(std::sin(time * 0.5) * 0.1f);
    Mat4 model = Mat4::multiply(Mat4::multiply(roll, pitch), yaw);
    Mat4 model2 = Mat4::multiply(Mat4::translate(0, bob * 0.5f, 0), model);
    Mat4 mvp = Mat4::multiply(Mat4::multiply(proj, view), model2);

    // Должна побайтово совпадать со struct Uniforms в MSL выше.
    struct { Mat4 mvp; float n0[4], n1[4], n2[4]; float lightDir[4]; float tint[4]; } u{};
    u.mvp = mvp;
    for (int r = 0; r < 3; ++r) { u.n0[r] = model2.m[0 * 4 + r]; u.n1[r] = model2.m[1 * 4 + r]; u.n2[r] = model2.m[2 * 4 + r]; }
    u.lightDir[0] = -0.5f; u.lightDir[1] = 0.7f; u.lightDir[2] = 0.8f; u.lightDir[3] = 0;
    u.tint[0] = 0.36f; u.tint[1] = 0.77f; u.tint[2] = 1.0f; u.tint[3] = 1.0f;

    impl->encoder->setRenderPipelineState(impl->pipeCrystal);
    impl->encoder->setVertexBuffer(impl->crystalBuffer, 0, 0);
    impl->encoder->setVertexBytes(&u, sizeof(u), 1);
    impl->encoder->setFragmentBytes(&u, sizeof(u), 1);
    impl->encoder->drawPrimitives(MTL::PrimitiveTypeTriangle, 0, impl->crystalVertexCount);
}

static void drawQuad(Renderer::Impl* impl, MTL::RenderPipelineState* pipe,
                     float x, float y, float w, float h) {
    float verts[] = { 0,0, 0,0,  1,0, 1,0,  0,1, 0,1,  1,0, 1,0,  1,1, 1,1,  0,1, 0,1 };
    auto* buf = impl->device->newBuffer(verts, sizeof(verts), MTL::ResourceStorageModeShared);
    float screen[2] = { impl->screenW, impl->screenH };
    float rect[4] = { x, y, w, h };
    impl->encoder->setRenderPipelineState(pipe);
    impl->encoder->setVertexBuffer(buf, 0, 0);
    impl->encoder->setVertexBytes(screen, sizeof(screen), 1);
    impl->encoder->setVertexBytes(rect, sizeof(rect), 2);
    impl->encoder->drawPrimitives(MTL::PrimitiveTypeTriangle, 0, 6);
    buf->release();
}

void Renderer::drawGlassPanel(float x, float y, float w, float h, float cornerRadius, Color4 tint) {
    if (!impl->drawable) return;
    float t[4] = {tint.r, tint.g, tint.b, tint.a};
    impl->encoder->setFragmentBytes(t, sizeof(t), 0);
    impl->encoder->setFragmentBytes(&cornerRadius, sizeof(cornerRadius), 3);
    drawQuad(impl.get(), impl->pipeGlass, x, y, w, h);
}

static Renderer::Impl* glyph(Renderer::Impl* impl, const std::string& text, float size, bool bold) {
    auto key = text + "#" + std::to_string(size) + (bold ? "b" : "");
    if (impl->glyphCache.count(key)) return impl;
    int w = 0, h = 0;
    unsigned char* buf = pf_rasterize_text(text.c_str(), size, bold ? 1 : 0, &w, &h);
    if (!buf || w == 0 || h == 0) { impl->glyphCache[key] = {nullptr, 0, 0}; return impl; }
    auto* desc = MTL::TextureDescriptor::texture2DDescriptor(MTL::PixelFormatRGBA8Unorm, w, h, false);
    auto* tex = impl->device->newTexture(desc);
    tex->replaceRegion(MTL::Region(0, 0, w, h), 0, buf, w * 4);
    pf_free_buffer(buf);
    impl->glyphCache[key] = {tex, float(w), float(h)};
    return impl;
}

void Renderer::drawText(const std::string& text, float x, float y, float pointSize, bool bold,
                        Color4 color, bool centerX) {
    if (!impl->drawable || text.empty()) return;
    glyph(impl.get(), text, pointSize, bold);
    auto key = text + "#" + std::to_string(pointSize) + (bold ? "b" : "");
    auto& g = impl->glyphCache[key];
    if (!g.tex) return;
    float drawX = centerX ? x - g.w / 2.0f : x;
    float c[4] = {color.r, color.g, color.b, color.a};
    impl->encoder->setFragmentTexture(g.tex, 0);
    impl->encoder->setFragmentBytes(c, sizeof(c), 0);
    drawQuad(impl.get(), impl->pipeGlyph, drawX, y, g.w, g.h);
}

float Renderer::textWidth(const std::string& text, float pointSize, bool bold) {
    glyph(impl.get(), text, pointSize, bold);
    auto key = text + "#" + std::to_string(pointSize) + (bold ? "b" : "");
    return impl->glyphCache[key].w;
}
