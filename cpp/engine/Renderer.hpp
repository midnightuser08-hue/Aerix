#pragma once
#include "Mat4.hpp"
#include <string>
#include <unordered_map>
#include <memory>

namespace MTL { class Device; class CommandQueue; class RenderPipelineState; class Buffer; class Texture; class Library; }
namespace CA { class MetalLayer; class MetalDrawable; }

struct Color4 { float r, g, b, a; };

// Всё рисование — чистый C++ поверх metal-cpp (официальные C++-биндинги Metal
// от Apple, ThirdParty/metal-cpp). Ни одной строчки Objective-C здесь нет:
// единственный мост к платформе — owner передаёт уже созданные Device/Layer
// (их обязан создать .mm-файл вьюхи, см. ios/EngineView.mm).
class Renderer {
public:
    Renderer();
    ~Renderer();

    void init(MTL::Device* device, CA::MetalLayer* layer);
    void resize(float widthPoints, float heightPoints, float scale);

    void beginFrame(double time);
    void endFrame();

    // Фон: дождь + мягкое свечение (аналог Backdrop из первой версии).
    void drawBackground(double time);

    // 3D-кристалл. dragX/dragY — накопленный угол поворота (пиксели жеста), bob — подъём/опускание -1..1.
    void drawCrystal(double time, float dragX, float dragY, float bob);

    // Панель в стиле Liquid Glass: скруглённый прямоугольник, полупрозрачный, с бликом по диагонали.
    // Настоящий backdrop-blur (сэмплинг кадра позади) Metal не делает в один проход без доп. рендер-таргета —
    // здесь честное визуальное приближение: градиент + блик, без изменения того, что происходит в игре.
    void drawGlassPanel(float x, float y, float w, float h, float cornerRadius, Color4 tint);

    // Текст через CoreText (PlatformBridge::pf_rasterize_text), кэшируется по (text,size,bold).
    // centerX=true — x считается центром, не левым краем.
    void drawText(const std::string& text, float x, float y, float pointSize, bool bold,
                  Color4 color, bool centerX = false);
    float textWidth(const std::string& text, float pointSize, bool bold);

    struct Impl; // публично объявлен, чтобы Renderer.cpp мог писать свободные helper-функции с Impl*

private:
    std::unique_ptr<Impl> impl;
};
