/**
 * библиотека для работы с клавиатурой на SEGA TeraDrive
 *
 * для SGDK
 *
 * BlodTor 2026 г.
 */

#ifndef _PC_KBD_H_
#define _PC_KBD_H_

// коды клавиш
#define KEY_ENTER       0x1C
#define KEY_W           0x11
#define KEY_A           0x1E
#define KEY_S           0x1F
#define KEY_D           0x20
#define KEY_SPACE       0x39
#define KEY_UP          0x48
#define KEY_LEFT        0x4B
#define KEY_RIGHT       0x4D
#define KEY_DOWN        0x50

/**
 * Инициализация
 *
 * обнуление массивов, очистка буфера клавиатуры
 */
void KBD_init(void);

/**
 * в массив key_state сохраняю нажатые клавиши на клавиатуре из буфера контроллера
 * вызывается каждый кадр основного цикла игры
 */
void KBD_update(void);

/**
 * проверка была ли нажата кнопка
 *
 * scancode - кнопка которая нажата
 * return 0 - не нажата, иначе 1
 */
u8 KBD_isKeyDown(u8 scancode);

#endif // _PC_KBD_H_
