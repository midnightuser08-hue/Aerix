#pragma once
#include "Renderer.hpp"
#include <string>
#include <vector>

// Вся логика экранов в одном месте: чистый C++, никакого UIKit/SwiftUI.
// EngineView.mm вызывает только tick()/onTouch*()/onResize() — остальное здесь.
class App {
public:
    App();
    ~App();

    void attach(MTL::Device* device, CA::MetalLayer* layer);
    void onResize(float widthPoints, float heightPoints, float scale);

    void tick(double time); // рисует один кадр

    void onTouchBegan(float x, float y, double time);
    void onTouchMoved(float x, float y);
    void onTouchEnded(float x, float y, double time);

private:
    enum class Stage { Login, Loading, Main, Settings };

    Renderer renderer;
    Stage stage = Stage::Login;
    float screenW = 390, screenH = 844;

    // --- login ---
    std::string loginError;
    bool loginBusy = false;
    void startLogin(const std::string& code);
    static void onCodeEntered(const char* text, void* self);

    // --- loading ---
    double loadingStart = 0;

    // --- main / демо-консоль ---
    bool demoRunning = false;
    double demoStart = 0;
    double demoDuration = 12;
    size_t shownLines = 0;
    bool askOpenGame = false;
    void startDemo(double time);

    // --- вращение кристалла (drag + инерция) ---
    bool dragging = false;
    float dragStartX = 0, dragStartY = 0;
    float dragBaseX = 0, dragBaseY = 0; // накопленный угол на начало текущего жеста
    float dragLiveX = 0, dragLiveY = 0; // смещение во время текущего жеста
    float flingX = 0, flingY = 0;
    double releasedAt = 0;
    double lastTouchTime = 0;
    float lastTouchX = 0, lastTouchY = 0;
    float currentDragX(double time) const;
    float currentDragY(double time) const;

    // --- settings ---
    bool checking = false;
    double checkStart = 0;
    std::string compatMessage;
    bool compatible = false;

    // --- layout/hit-testing (см. App.cpp: прямоугольники кнопок в пиксельных координатах) ---
    struct Rect { float x, y, w, h; bool contains(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h; } };
    Rect loginButtonRect() const;
    Rect startButtonRect() const;
    Rect tabHomeRect() const;
    Rect tabSettingsRect() const;
    Rect checkButtonRect() const;
    Rect logoutButtonRect() const;

    void drawLogin(double time);
    void drawLoading(double time);
    void drawMain(double time);
    void drawSettings(double time);
    void drawGlassButton(Rect r, const std::string& label, bool disabled = false);
};
