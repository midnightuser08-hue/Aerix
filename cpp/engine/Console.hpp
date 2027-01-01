#pragma once
#include <vector>
#include <string>

// Визуальный лог демо-экрана. Ничего не патчит и не внедряет —
// только печатает строки построчно с прогрессом. См. README про DEMO.
namespace Console {
    enum class Kind { Info, Ok, Warn, Bad, Cmd };

    struct Line { std::string text; Kind kind; };

    const std::vector<Line>& lines();
    Kind kindOf(const std::string& text);
}
