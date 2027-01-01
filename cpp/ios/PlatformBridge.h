#pragma once
// Чистый C-интерфейс: весь движок (engine/*) видит только эти функции
// и ни одного заголовка Objective-C/UIKit/Foundation.
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ID устройства (Keychain, переживает переустановку). Буфер >= 64 байт.
void pf_get_device_id(char* out, size_t outSize);

// "17.2.1" и т.п. — UIDevice.systemVersion. Единственная причина мостика сюда:
// настоящую версию iOS без UIKit не получить (в отличие от модели устройства,
// которую engine/Compat.cpp читает сам через POSIX uname()).
void pf_system_version(char* out, size_t outSize);

// POST JSON на Supabase RPC, синхронно (вызывается из фонового потока движка).
// Возвращает true и пишет тело ответа в out при HTTP 200.
bool pf_http_post_json(const char* url, const char* apiKey, const char* jsonBody,
                        char* out, size_t outSize);

// Открыть deep-link (standoff2://), результат — в callback на следующем тике.
void pf_open_url(const char* url);
bool pf_take_open_url_result(void); // true если открылось, вызывать раз за тик

// Буфер обмена и тактильный отклик
void pf_copy_to_clipboard(const char* text);
void pf_haptic_success(void);
void pf_haptic_error(void);

// Системный текстовый алерт для ввода кода (минимальный мост к UIKit,
// потому что полноценную экранную клавиатуру движок сам не рисует).
typedef void (*pf_text_callback)(const char* text, void* user);
void pf_prompt_text(const char* title, const char* placeholder, bool secure,
                     pf_text_callback cb, void* user);

// Растеризация текста (поддерживает кириллицу через системный шрифт) в RGBA8,
// premultiplied alpha, белым по прозрачному — движок красит квадом по тинту.
// Движок сам не рисует буквы: это было бы полноценным рендером шрифтов
// ради пары экранов, CoreText уже умеет это лучше и бесплатно.
unsigned char* pf_rasterize_text(const char* utf8, float pointSize, int bold,
                                  int* outWidth, int* outHeight);
void pf_free_buffer(unsigned char* buf);

#ifdef __cplusplus
}
#endif
