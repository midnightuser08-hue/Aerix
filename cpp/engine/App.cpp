#include "App.hpp"
#include "License.hpp"
#include "Console.hpp"
#include "Compat.hpp"
#include "../ios/PlatformBridge.h"
#include <thread>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <algorithm>

// Замени на свои значения из activate.sql / Supabase dashboard.
namespace { namespace Config {
    const std::string supabaseUrl = "https://ТВОЙ-ПРОЕКТ.supabase.co";
    const std::string supabaseKey = "ТВОЙ-PUBLISHABLE-KEY";
    const char* gameURL = "standoff2://";
}}

// Результат фонового запроса логина (поток пишет, tick() на главном потоке читает).
static std::atomic<int> g_loginResult{-1}; // -1 нет, 0 ok, 1 used, 2 invalid, 3 network

App::App() = default;
App::~App() = default;

void App::attach(MTL::Device* device, CA::MetalLayer* layer) { renderer.init(device, layer); }

void App::onResize(float w, float h, float scale) {
    screenW = w; screenH = h;
    renderer.resize(w, h, scale);
}

// ------------------------------------------------------------------ helpers

float App::currentDragX(double time) const {
    if (dragging) return dragBaseX + dragLiveX;
    float k = 1.0f - std::exp(-4.0 * (time - releasedAt));
    return dragBaseX + flingX * k;
}
float App::currentDragY(double time) const {
    if (dragging) return dragBaseY + dragLiveY;
    float k = 1.0f - std::exp(-4.0 * (time - releasedAt));
    return dragBaseY + flingY * k;
}

App::Rect App::loginButtonRect() const { return {screenW / 2 - 140, screenH - 140, 280, 56}; }
App::Rect App::startButtonRect() const { return {screenW / 2 - 140, screenH - 140, 280, 56}; }
App::Rect App::tabHomeRect() const { return {screenW / 2 - 150, screenH - 64, 140, 48}; }
App::Rect App::tabSettingsRect() const { return {screenW / 2 + 10, screenH - 64, 140, 48}; }
App::Rect App::checkButtonRect() const { return {screenW / 2 - 140, screenH - 160, 280, 56}; }
App::Rect App::logoutButtonRect() const { return {screenW / 2 - 90, screenH - 92, 180, 28}; }

// ------------------------------------------------------------------ login

void App::onCodeEntered(const char* text, void* self) {
    auto* app = static_cast<App*>(self);
    if (text && text[0]) app->startLogin(text);
}

void App::startLogin(const std::string& code) {
    loginBusy = true;
    loginError.clear();
    g_loginResult = -1;
    std::thread([code] {
        auto r = License::activate(code, Config::supabaseUrl, Config::supabaseKey);
        g_loginResult = int(r);
    }).detach();
}

// ------------------------------------------------------------------ demo

void App::startDemo(double time) {
    demoRunning = true;
    demoStart = time;
    demoDuration = 10.0 + (std::fmod(time, 1.0)) * 5.0; // 10–15 сек, как в исходнике
    shownLines = 0;
    askOpenGame = false;
}

// ------------------------------------------------------------------ tick

void App::tick(double time) {
    renderer.beginFrame(time);
    renderer.drawBackground(time);

    switch (stage) {
        case Stage::Login: drawLogin(time); break;
        case Stage::Loading: drawLoading(time); break;
        case Stage::Main: drawMain(time); break;
        case Stage::Settings: drawSettings(time); break;
    }

    renderer.endFrame();

    // --- обработка фоновых результатов (сеть/таймеры), после кадра ---
    if (loginBusy) {
        int r = g_loginResult.load();
        if (r != -1) {
            loginBusy = false;
            g_loginResult = -1;
            if (r == 0) { // ok
                stage = Stage::Loading;
                loadingStart = time;
                pf_haptic_success();
            } else {
                loginError = r == 1 ? "Код уже привязан к другому устройству"
                           : r == 2 ? "Неверный код" : "Нет связи с сервером";
                pf_haptic_error();
            }
        }
    }
    if (stage == Stage::Loading && time - loadingStart > 1.6) {
        stage = Stage::Main;
    }
    if (demoRunning) {
        double p = (time - demoStart) / demoDuration;
        size_t want = std::min(Console::lines().size(), size_t(p * Console::lines().size()));
        shownLines = want;
        if (p >= 1.0) { demoRunning = false; askOpenGame = true; }
    }
    if (askOpenGame) {
        askOpenGame = false;
        pf_open_url(Config::gameURL);
    }
    if (checking && time - checkStart > 2.2) {
        checking = false;
        auto c = Compat::run();
        compatible = c.ok;
        compatMessage = c.message;
    }
}

// ------------------------------------------------------------------ draw: Login

void App::drawLogin(double time) {
    float cx = screenW / 2;
    renderer.drawText("AERIX REMASTER", cx, screenH * 0.28f, 30, true, {1, 1, 1, 1}, true);
    renderer.drawText("Введите ID CODE", cx, screenH * 0.28f + 44, 15, false, {0.7f, 0.7f, 0.7f, 1}, true);
    if (!loginError.empty())
        renderer.drawText(loginError, cx, screenH * 0.28f + 70, 13, false, {1, 0.4f, 0.4f, 1}, true);

    auto r = loginButtonRect();
    drawGlassButton(r, loginBusy ? "Проверка..." : "Войти / ID CODE", loginBusy);
}

// ------------------------------------------------------------------ draw: Loading

void App::drawLoading(double time) {
    float p = std::min(1.0, (time - loadingStart) / 1.6);
    renderer.drawCrystal(time, 0, 0, std::sin(time * 1.3));
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", int(p * 100));
    renderer.drawText(buf, screenW / 2, screenH * 0.5f, 34, true, {1, 1, 1, 1}, true);
    renderer.drawText("Загрузка", screenW / 2, screenH * 0.5f + 40, 14, false, {0.7f, 0.7f, 0.7f, 1}, true);
    renderer.drawGlassPanel(screenW / 2 - 90, screenH * 0.58f, 180, 6, 3, {0.36f, 0.77f, 1, 0.25f});
    renderer.drawGlassPanel(screenW / 2 - 90, screenH * 0.58f, 180 * float(p), 6, 3, {0.36f, 0.77f, 1, 0.9f});
}

// ------------------------------------------------------------------ draw: Main (демо-эксплойт)

void App::drawMain(double time) {
    float bob = std::sin(time * 1.3);
    renderer.drawCrystal(time, currentDragX(time), currentDragY(time), bob);

    float cx = screenW / 2;
    renderer.drawText("AERIX REMASTER", cx, screenH * 0.06f, 22, true, {1, 1, 1, 1}, true);
    renderer.drawText("standoff2 - 1.2.0", cx, screenH * 0.06f + 28, 13, false, {0.7f, 0.7f, 0.7f, 1}, true);

    renderer.drawGlassPanel(cx - 56, screenH * 0.06f + 48, 112, 24, 12, {0.36f, 0.77f, 1, 0.18f});
    renderer.drawText("build - 1.0 · demo", cx, screenH * 0.06f + 52, 11, true, {0.36f, 0.77f, 1, 1}, true);

    if (demoRunning || askOpenGame || shownLines > 0) {
        float cy = screenH * 0.5f, cw = screenW - 48, ch = 220;
        renderer.drawGlassPanel(24, cy, cw, ch, 18, {1, 1, 1, 0.05f});

        auto& lines = Console::lines();
        char stageBuf[24];
        snprintf(stageBuf, sizeof(stageBuf), "STAGE %zu/%zu", shownLines, lines.size());
        renderer.drawText(stageBuf, 40, cy + 14, 11, true, {0.36f, 0.77f, 1, 1});
        renderer.drawText(demoRunning ? "* RUNNING" : "* DONE", 24 + cw - 90, cy + 14, 11, true,
                          demoRunning ? Color4{1, 0.85f, 0.2f, 1} : Color4{0.36f, 0.77f, 1, 1});

        float y = cy + 36;
        size_t first = shownLines > 10 ? shownLines - 10 : 0; // последние 10 строк — как автоскролл консоли
        for (size_t i = first; i < shownLines; ++i) {
            const auto& line = lines[i];
            Color4 c = line.kind == Console::Kind::Bad ? Color4{1, 0.3f, 0.3f, 1}
                      : line.kind == Console::Kind::Warn ? Color4{1, 0.85f, 0.2f, 1}
                      : line.kind == Console::Kind::Ok ? Color4{0.36f, 0.77f, 1, 1}
                      : line.kind == Console::Kind::Cmd ? Color4{1, 1, 1, 1}
                      : Color4{1, 1, 1, 0.55f};
            renderer.drawText(line.text, 40, y, 11, false, c);
            y += 17;
        }
    }

    auto r = startButtonRect();
    char label[32];
    if (demoRunning) {
        double p = (time - demoStart) / demoDuration;
        snprintf(label, sizeof(label), "Демо %d%%", int(std::min(1.0, p) * 100));
    } else {
        snprintf(label, sizeof(label), "START DEMO");
    }
    drawGlassButton(r, label, demoRunning);

    drawGlassButton(tabHomeRect(), "Главная");
    drawGlassButton(tabSettingsRect(), "Settings");
}

// ------------------------------------------------------------------ draw: Settings

void App::drawSettings(double time) {
    float cx = screenW / 2;
    renderer.drawText("Settings", 24, screenH * 0.08f, 28, true, {1, 1, 1, 1});

    renderer.drawGlassPanel(24, screenH * 0.16f, screenW - 48, 56, 16, {1, 1, 1, 0.05f});
    renderer.drawText("ID устройства", 40, screenH * 0.16f + 10, 13, false, {1, 1, 1, 1});
    renderer.drawText(License::deviceId(), 40, screenH * 0.16f + 32, 10, false, {0.6f, 0.6f, 0.6f, 1});

    if (checking) {
        renderer.drawText("Определяем устройство и iOS", cx, screenH * 0.42f, 14, false, {0.7f, 0.7f, 0.7f, 1}, true);
    } else if (!compatMessage.empty()) {
        renderer.drawText(compatMessage, cx, screenH * 0.40f, 15, false,
                          compatible ? Color4{0.36f, 0.77f, 1, 1} : Color4{1, 1, 1, 1}, true);
    }

    drawGlassButton(checkButtonRect(), checking ? "Проверка..." : "Проверить совместимость", checking);
    drawGlassButton(logoutButtonRect(), "Выйти");
    drawGlassButton(tabHomeRect(), "Главная");
    drawGlassButton(tabSettingsRect(), "Settings");
}

void App::drawGlassButton(Rect r, const std::string& label, bool disabled) {
    renderer.drawGlassPanel(r.x, r.y, r.w, r.h, r.h / 2, {0.36f, 0.77f, 1, disabled ? 0.18f : 0.4f});
    renderer.drawText(label, r.x + r.w / 2, r.y + r.h / 2 - 8, 15, true,
                      {1, 1, 1, disabled ? 0.5f : 1.0f}, true);
}

// ------------------------------------------------------------------ touch

void App::onTouchBegan(float x, float y, double time) {
    dragStartX = x; dragStartY = y;
    lastTouchX = x; lastTouchY = y; lastTouchTime = time;
    dragLiveX = dragLiveY = 0;
    // Кристалл крутим жестом только когда он есть на экране и выше кнопок/панелей.
    dragging = (stage == Stage::Main || stage == Stage::Loading) && y < screenH * 0.42f;
}

void App::onTouchMoved(float x, float y) {
    if (!dragging) return;
    dragLiveX = x - dragStartX;
    dragLiveY = y - dragStartY;
}

void App::onTouchEnded(float x, float y, double time) {
    bool wasTap = std::abs(x - dragStartX) < 8 && std::abs(y - dragStartY) < 8;
    if (dragging) {
        double dt = time - lastTouchTime;
        float velX = dt > 0.0001 && dt < 0.2 ? (x - lastTouchX) / float(dt) : 0;
        float velY = dt > 0.0001 && dt < 0.2 ? (y - lastTouchY) / float(dt) : 0;
        dragBaseX += dragLiveX;
        dragBaseY += dragLiveY;
        flingX = velX * 0.25f;
        flingY = velY * 0.25f;
        releasedAt = time;
        dragging = false;
        dragLiveX = dragLiveY = 0;
    }
    if (!wasTap) return;

    switch (stage) {
    case Stage::Login:
        if (loginButtonRect().contains(x, y) && !loginBusy)
            pf_prompt_text("ID CODE", "ID CODE", true, &App::onCodeEntered, this);
        break;
    case Stage::Loading:
        break;
    case Stage::Main:
        if (startButtonRect().contains(x, y) && !demoRunning) startDemo(time);
        else if (tabSettingsRect().contains(x, y)) stage = Stage::Settings;
        break;
    case Stage::Settings:
        if (tabHomeRect().contains(x, y)) stage = Stage::Main;
        else if (checkButtonRect().contains(x, y) && !checking) { checking = true; checkStart = time; }
        else if (logoutButtonRect().contains(x, y)) { stage = Stage::Login; loginError.clear(); }
        break;
    }
}
