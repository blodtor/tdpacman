/**
 * реализация библиотеки для работы с клавиатурой на SEGA TeraDrive
 *
 * для SGDK
 *
 * BlodTor 2026 г.
 */

#include "types.h"
#include "memory.h"

#include "pc_kbd.h"

// Адреса портов контроллера клавиатуры 8042 в адресном пространстве Motorola 68000
#define TD_KBD_DATA     (*(volatile u8*)0xAF0060)
#define TD_KBD_STATUS   (*(volatile u8*)0xAF0064)

// Биты регистра статуса 0x64
// Output Buffer Full (есть данные для чтения)
#define KBD_STAT_OBF    0x01
// Данные пришли от PS/2 мыши, а не от клавиатуры
#define KBD_STAT_AUXB   0x20

// Массив текущих состояний клавиш (1 = нажата, 0 = отпущена)
static u8 key_state[128];
static u8 e0_prefix = 0;

/**
 * Инициализация
 *
 * обнуление массивов, очистка буфера клавиатуры
 */
void KBD_init() {
	memset(key_state, 0, sizeof(key_state));
	e0_prefix = 0;

	// Очищаем буфер контроллера от старых нажатий (если нажимали клавиши в DOS)
	while (TD_KBD_STATUS & KBD_STAT_OBF) {
		volatile u8 dummy = TD_KBD_DATA;
		(void) dummy;
	}
}

/**
 * в массив key_state сохраняю нажатые клавиши на клавиатуре из буфера контроллера
 * вызывается каждый кадр основного цикла игры
 */
void KBD_update() {
	// Вычитываем все накопленные за кадр скан-коды из буфера
	while (TD_KBD_STATUS & KBD_STAT_OBF) {
		u8 status = TD_KBD_STATUS;
		u8 code = TD_KBD_DATA;

		// Игнорируем пакеты от PS/2 мыши
		if (status & KBD_STAT_AUXB) {
			continue;
		}

		// Обработка префикса расширенных клавиш (стрелки, правый Ctrl/Alt и т.д.)
		if (code == 0xE0) {
			e0_prefix = 1;
			continue;
		}

		// Игнорируем префикс Pause/Break (0xE1)
		if (code == 0xE1) {
			continue;
		}

		// Бит 7 определяет событие: 0 = нажатие (Make), 1 = отпускание (Break)
		u8 is_released = (code & 0x80) ? 1 : 0;
		u8 clean_code = code & 0x7F;

		if (clean_code < 128) {
			key_state[clean_code] = is_released ? 0 : 1;
		}

		// Сбрасываем флаг префикса после обработки основного кода
		e0_prefix = 0;
	}
}

/**
 * проверка была ли нажата кнопка
 *
 * scancode - кнопка которая нажата
 * return 0 - не нажата, иначе 1
 */
u8 KBD_isKeyDown(u8 scancode) {
	if (scancode < 128) {
		return key_state[scancode];
	}
	return 0;
}
