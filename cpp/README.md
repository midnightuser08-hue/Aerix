# AERIX Remaster — C++ / Metal версия

Вся логика и рендер — чистый C++ поверх **metal-cpp** (официальные C++-биндинги
Metal от Apple, лежат в `ThirdParty/metal-cpp`). SwiftUI нет вообще.

## Почему всё-таки два файла Objective-C++

На iOS нельзя запустить приложение вообще без `UIApplicationMain` и хотя бы
одного `UIView`/`UIViewController` — это верно и для Unity, и для Unreal, и для
любого C++-движка в App Store. Поэтому честно, а не "типа 100% C++":

- `ios/main.mm`, `ios/AppDelegate.*` — 20 строк, просто точка входа.
- `ios/EngineView.mm` — держит `CAMetalLayer` + `CADisplayLink`, пересылает тики
  и тачи в `App` (один `(__bridge ...)`-каст на объект, без боли).
- `ios/PlatformBridge.mm` — HWID (Keychain), сеть (Supabase), deep-link в игру,
  растеризация текста (CoreText, поддерживает кириллицу) и системный алерт
  для ввода кода. Всё остальное вызывается из C++ как обычные функции.

Всё остальное — `engine/*.hpp/.cpp` — не видит ни одного символа UIKit/Foundation.

## Что где

- `engine/App.*` — состояния экрана (login/loading/main/settings), хит-тесты кнопок, тач-жесты.
- `engine/Renderer.*` — Metal-рендер: фон (дождь+свечение), 3D-кристалл (настоящая
  геометрия + освещение, не Canvas-проекция как в SwiftUI-версии), Liquid-Glass
  панели (приближение: скруглённый прямоугольник + блик, без реального backdrop-blur —
  Metal не умеет сэмплить то, что уже отрисовано, без отдельного прохода), текст.
- `engine/Geometry.cpp` — меш кристалла (шестигранная бипирамида).
- `engine/Console.cpp` — строки демо-лога "эксплойта". Это **DEMO**: ничего не
  патчит, не инжектит и не трогает игру — см. предыдущее сообщение в чате,
  почему рабочий эксплойт я не делаю.
- `engine/License.*`, `activate.sql` — один код = одно устройство, проверка на сервере.
- `engine/Compat.*` — проверка модели устройства (POSIX `uname()`) и версии iOS.

## Сборка в Xcode

1. File → New → Project → **App**, интерфейс *SwiftUI* не выбирать — это не важно,
   всё равно удалите сгенерированные `.swift`-файлы.
2. Перетащите в проект `engine/`, `ios/`, `ThirdParty/metal-cpp/` (папками,
   "Create groups", без "copy" — уже рядом с проектом).
3. Удалите сгенерированный `SceneDelegate`/`ContentView.swift`, если есть.
4. Build Settings:
   - **C++ Language Dialect** → GNU++17 или новее.
   - **Header Search Paths** → добавить путь до `ThirdParty/metal-cpp`.
   - **Objective-C Automatic Reference Counting** → Yes (ARC) — все реальные
     `.mm`-файлы рассчитаны на ARC, metal-cpp-объекты мы релизим вручную сами
     через `->release()`, это не конфликтует.
5. Link Binary With Libraries: `Metal`, `QuartzCore`, `UIKit`, `Foundation`, `Security`.
6. Info.plist: добавить `standoff2` (или нужную схему) в
   `LSApplicationQueriesSchemes`, если будете проверять `canOpenURL`.
7. `engine/App.cpp` → вписать свои `supabaseUrl`/`supabaseKey` (см. `activate.sql`).

## Важные упрощения (честно, а не молча)

- **Liquid Glass** — это визуальное приближение (полупрозрачность + блик +
  скруглённый SDF-прямоугольник), а не настоящий системный материал `glassEffect()`
  из SwiftUI iOS 26/27: тот завязан на приватный композитор системы, из чистого
  Metal-шейдера его не воспроизвести один-в-один.
- **Текст** — рисуется через CoreText-растеризацию в текстуру (см. `PlatformBridge::pf_rasterize_text`),
  не через свой шрифтовой движок — иначе пришлось бы писать атлас шрифта и шейпинг с нуля
  ради пары экранов.
- **Инерция вращения кристалла** — упрощённая оценка скорости по последним двум
  точкам тача, не полноценный `UIPanGestureRecognizer` с `predictedEndTranslation`.
- Я не компилировал это в Xcode (тут нет macOS/Xcode-тулчейна) — проверил вручную
  баланс скобок и соответствие сигнатур metal-cpp по его заголовкам. Первая сборка
  может потребовать мелких правок (например, версии metal-cpp под твой SDK).
