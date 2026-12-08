#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <bios.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <io.h>
#include <sys/stat.h>
#include <malloc.h>

#include "md.h"
// хранит последнее записанное значение старшего регистра окна (порт 0x1167)
// отвечает за самые старшие 4 бита 24-битного адреса Mega Drive
// addr & 0xF00000, то есть выбор мегабайтного блока от 0x000000 до 0xF00000
unsigned char last_upper = 0xFF;

// хранит последнее записанное значение младшего регистра окна (порт 0x1166)
// отвечает за средние 7 бит адреса (addr & 0x0FE000, сдвинутые вправо на 12 бит),
// определяя конкретный 8-килобайтный блок внутри выбранного мегабайта
unsigned char last_lower = 0xFF;

// Используется для сохранения старшей части адреса (last_upper)
// перед переключением окна на другое устройство.
unsigned char saved_upper;

// Используется для сохранения младшей части адреса (last_lower)
unsigned char saved_lower;

// дальний указатель (far) на область памяти по физическому адресу CE00:0000 (линейный адрес 0xCE000),
// через который программа на стороне PC обращается к 8-килобайтному окну памяти Sega Mega Drive.
unsigned char far *mdMemory = (unsigned char far*) 0xCE000000;

// указатель на тот же адрес, чтобы записывать в VDP и регистры Mega Drive сразу "словами"
unsigned int far *mdMemoryW = (unsigned int far*) 0xCE000000;

// указатель на тот же адрес, чтобы записывать в VDP и регистры Mega Drive сразу двойными словами.
unsigned long far *mdMemoryL = (unsigned long far*) 0xCE000000;

// дальний указатель (far) на начало области системного BIOS по физическому адресу F000:0000 (линейный адрес 0xF0000),
// чтобы программа могла проверить, запущена ли она на настоящем компьютере Sega TeraDrive.
unsigned char far *pcBIOS = (unsigned char far*) 0xF0000000;

// каталожный номер прошивки IBM, по которой программа проверяет, что она действительно запущена на
// настоящем компьютере Sega TeraDrive, а не на обычном IBM PC или эмуляторе
char biosVersion[] = "79F2478";

// массив для загрузки шрифта из 96 печатных символов ASCII
// в стандартном растровом формате 8×8 пикселей - 768 байт
unsigned char font[768];

// значения для внутренних конфигурационных регистров видеопроцессора (VDP) Sega Mega Drive
// В функции MD_startVDP() цикл отправляет их в порт управления VDP (VDP_CONTROL)
const unsigned char VDP_SETUP[] = {
0x04, // Регистр #0 - (00000100b) Mode Set Register 1: бит 2 = 1 включает расширенную палитру (полные 9 бит цвета Mega Drive вместо 3-битной
      // совместимости со старой Master System). Горизонтальные прерывания (H-Int) отключены, счетчик H/V разрешен.
0x04, // Регистр #01 = 0x04 (00000100b) - Mode Set Register 2: бит 2 = 1 включает режим работы Mega Drive (Mode 5).
      // бит 6 = 0 - оставляет экран выключенным на время первоначальной загрузки тайлов и палитры (включится позже командой VDP_ENABLE_SCREEN).
      // высота экрана установлена в 224 пикселя (стандарт NTSC, 28 тайлов по вертикали), DMA и V-Int выключены.
0x30, // Регистр #02 = 0x30 - адрес плоскости A (Plane A Name Table):
      // 0x30 << 10 = 0xC000. Именно поэтому в MD_print используется базовый адрес 0xC000 для вывода текста.
0x3C, // Регистр #03 = 0x3C - адрес слоя окна (Window Name Table):
      // 0x3C << 10 = 0xF000. Используется для неподвижных панелей интерфейса (HUD).
0x07, // Регистр #04 = 0x07 - адрес плоскости B (Plane B Name Table):
      // 0x07 << 13 = 0xE000. Второй фоновый слой (параллакс).
0x6C, // Регистр #05 = 0x6C - адрес таблицы спрайтов (Sprite Attribute Table):
      // 0x6C << 9 = 0xD800. Здесь хранятся координаты, размеры и номера тайлов всех спрайтов.
0x00, // Регистр #06 = 0x00 - базовый адрес генератора паттернов спрайтов:
      // оставляется 0x00 в стандартном режиме 64 КБ VRAM.
0x00, // Регистр #07 = 0x00 - цвет фона (Background Color):
      // задает цвет бордюра и пустого экрана: палитра 0, индекс цвета 0 (0x00).
0x00, // Регистр #08 = 0x00: неиспользуемый регистр (остался от обратной совместимости с Sega Master System)
0x00, // Регистр #09 = 0x00: неиспользуемый регистр (остался от обратной совместимости с Sega Master System)
0xFF, // Регистр #10 = 0xFF - счетчик горизонтальных прерываний (H-Int Counter):
      // значение 255 (0xFF) означает, что прерывание по строке развертки
      // не сработает внутри видимой области экрана (224 строки).
0x00, // Регистр #11 = 0x00 - Mode Set Register 3:
      // устанавливает полноэкранный скроллинг по вертикали и горизонтали (без построчного или поколоночного сдвига),
      // внешние прерывания (EX-Int) отключены.
0x81, // Регистр #12 = 0x81 (10000001b) - Mode Set Register 4:
      // биты 7 и 0 = 1 включают режим ширины экрана H40 — 320 пикселей (40 тайлов по горизонтали).
      // чересстрочная развертка (Interlace) и режим теней/подсветки (Shadow/Highlight) выключены.
0x37, // Регистр #13 = 0x37 - адрес таблицы горизонтального скроллинга (H-Scroll Table):
      // 0x37 << 10 = 0xDC00.
0x00, // Регистр #14 = 0x00 - базовый адрес генератора паттернов плоскостей:
      // для стандартного режима 64 КБ VRAM всегда 0x00.
0x02, // Регистр #15 = 0x02 - шаг автоинкремента (Auto-Increment):
      // после каждой записи слова в порт данных VDP (VDP_DATA) внутренний указатель адреса в видеопамяти
      // автоматически увеличивается на 2 байта. Это позволяет загружать тайлы и строки текста потоком без повторной отправки адреса.
0x01, // Регистр #16 = 0x01 (00000001b) - Размер плоскостей A и B (Plane Size):
      // устанавливает виртуальный размер поля "игры" в 64×32 тайла (512×256 пикселей).
      // поэтому в MD_print переход на новую строку рассчитывается как y * 128 (64 тайла × 2 байта на ячейку = 128 байт на строку).
0x00, // Регистр #17 = 0x00 - позиция слоя окна (Window H Position)
0x00, // Регистр #18 = 0x00 - позиция слоя окна (Window V Position)
      // Регистры 17 и 18 = 0 - cлой Window отключен (сдвинут в нулевую позицию, не перекрывает экран).
0xFF, // Регистр #19 = 0xFF - длина DMA (DMA Length Low):
0xFF, // Регистр #20 = 0xFF - длина DMA (DMA Length High):
      // Регистры 19 и 20 задают длину передачи DMA (0xFFFF), здесь просто инициализируются максимальным значением.
0x00, 0x00, 0x00 // Регистры #21 = 0x00, #22 = 0x00, #23 = 0x00 - адрес источника DMA (DMA Source Low / Mid / High):
                 // обнуляют адрес источника и режим DMA перед началом работы.

};

// таймаут для захвата шины Z80
unsigned int busTimeout = 100;

// хранит оригинальный номер текущей 8-килобайтной страницы системного ПЗУ Mega Drive (TeraDrive Boot ROM)
unsigned char orig_1160;

// хранит оригинальное значение контроля доступа к памяти и ПЗУ (Memory / ROM Control)
// Отвечает за разрешение доступа процессора 68000 к системному ПЗУ (бит 0x01) и
// за открытие 8-килобайтного окна памяти Mega Drive в адресном пространстве PC (бит 0x02).
unsigned char orig_1163;

// хранит оригинальное значение управления сбросом 68000 и маршрутизацией видеовыхода (System & Video Control)
// порт для целостности картинки в лаунчере. Бит 0x01 управляет линией сброса процессора Motorola 68000 (запущен он или остановлен),
// а бит 0x04 переключает вывод изображения между монитором VGA и композитным видеовыходом (тюльпанами).
unsigned char orig_1164;

// хранит оригинальное значение младшего регистра адреса окна (Window Address Low)
// хранит средние биты 24-битного адреса Mega Drive (A13–A19), определяя, какой именно 8-килобайтный блок отображается в окно PC.
unsigned char orig_1166;

// хранит оригинальное значение старшего регистра адреса окна (Window Address High)
// Хранит старшие 4 бита адреса Mega Drive (A20–A23), задавая мегабайтный сегмент для окна доступа.
unsigned char orig_1167;

/**
 * Конвертирует одну строку пикселей монохромного шрифта (1 байт = 8 пикселей по 1 биту) в формат видеопамяти
 * (VRAM) Sega Mega Drive (4 байта = 8 пикселей по 4 бита).
 *
 * Видеопроцессор (VDP) Sega Mega Drive не умеет работать с 1-битными (черно-белыми) картинками напрямую.
 * В его видеопамяти каждый пиксель тайла всегда кодируется 4 битами (полубайтом / нибблом),
 * что позволяет выбрать один из 16 цветов текущей палитры (от 0x0 до 0xF).
 *
 * in - данные шрифта загруженные из файла
 * return - данные конвертированные для VDP
 */
unsigned long byteToDword(unsigned char in) {
	unsigned long thisLong = 0;

	for (int k = 0; k < 8; k++) {
		if (in & (1 << k)) {
			thisLong |= (unsigned long) 0x0000000F << (unsigned long) (k * 4);
		}
	}

	return thisLong;
}

/**
 * Cохраняем значения которые были до зпуска программы чтоб  в конце их можно быловосстановить
 */
void MD_saveState() {
    orig_1160 = inp(0x1160);
    orig_1163 = inp(0x1163);
    orig_1164 = inp(0x1164);
    orig_1166 = inp(0x1166);
    orig_1167 = inp(0x1167);
}

/**
 * Инициализвция сеговкой части TeraDrive
 */
void MD_init() {
	MD_saveState();
	// Выбирает 8-килобайтную страницу системного ПЗУ прошивки TeraDrive (Boot ROM) для процессорной части Mega Drive.
	// Значение 0x21 включает стандартную страницу загрузчика, которая инициализирует шину Motorola 68000 при старте.
	outp(0x1160, 0x21);

	// Рзрешаеем процессору Motorola 68000 обращаться к выбранному
	// системному ПЗУ при снятии сигнала сброса (Reset), чтобы он мог выполнить начальный код загрузки.
	outp(0x1163, 0x01);

	// нулевые значения в следующих двух регистрах заставляют загрузочный код 68000 просканировать первые 640 КБ оперативной памяти PC
	// в поиске специальных сигнатур («магических слов» вроде "SEGA")
	outp(0x1166, 0x00);
	outp(0x1167, 0x00);
}

/**
 *  Отправляет команду 0x81 (10000001b) в системный порт управления 0x1164, чтобы снять сигнал аппаратного сброса (Reset)
 *  с процессора Motorola 68000 и запустить консольную часть Sega Mega Drive.
 */
void MD_boot68K() {
	outp(0x1164, 0x81); // Bit 0 on releases 68K from reset.
}

/**
 * Включает аппаратный доступ к 8-килобайтному окну памяти Sega Mega Drive со стороны процессора PC (80286),
 * устанавливая второй бит (0x02) в системном порту управления памятью 0x1163.
 */
void MD_enableWindow() {
	outp(0x1163, inp(0x1163) | 0x02);
}

/**
 * переключает аппаратное 8-килобайтное окно моста TeraDrive на нужный участок 24-битного адресного пространства Sega Mega Drive,
 * записывая старшую и младшую части адреса в порты 0x1167 и 0x1166.
 *
 * addr - адрес на основе которого вычисляем участок 24-битного адресного пространства Sega Mega Driv для переключения окна
 */
void MD_updateWindow(long addr) {
	unsigned char lower, upper;
	upper = (unsigned char) ((addr & 0xF00000) >> 20);
	lower = (unsigned char) ((addr & 0x0FE000) >> 12);
	if (upper != last_upper || lower != last_lower) {
		outp(0x1167, upper);
		outp(0x1166, lower);
	}
	last_upper = upper;
	last_lower = lower;
}

/**
 * Запоминает текущее положение 8-килобайтного окна памяти Mega Drive
 */
void MD_saveWindow() {
	saved_upper = last_upper;
	saved_lower = last_lower;
}

/**
 *  Возвращает 8-килобайтное окно доступа к памяти Mega Drive в сохранённое ранее положение,
 *  если во время работы вспомогательной функции оно было переключено на другой адрес.
 */
void MD_restoreWindow() {
	if (saved_upper != last_upper || saved_lower != last_lower) {
		outp(0x1167, saved_upper);
		outp(0x1166, saved_lower);
	}
	last_upper = saved_upper;
	last_lower = saved_lower;
}

/**
 *  Настраивает дальние (far) указатели в оперативной памяти PC на фактический сегмент,
 *  в котором аппаратный мост TeraDrive открыл 8-килобайтное окно доступа к Mega Drive.
 *
 *  base - старший байт сегмента окна (например, 0xCE для стандартного сегмента CE00h, или 0xCA / 0xD0, если в
 *          BIOS Setup или перемычками TeraDrive выбран другой свободный блок в верхней памяти UMA).
 */
void MD_setBase(unsigned char base) {
	unsigned long newBase = (unsigned long) base << 24;
	mdMemory = (unsigned char far*) newBase;
	mdMemoryW = (unsigned int far*) newBase;
	mdMemoryL = (unsigned long far*) newBase;
}

/**
 * Записывает один байт (data) в память или порт ввода-вывода Sega Mega Drive
 * по указанному 24-битному адресу addr, используя текущее 8-килобайтное окно доступа.
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать  (байт)
 */
void MD_memoryWriteB(unsigned long addr, unsigned char data) {
	unsigned int offset = (unsigned int) (addr & 0x001FFF);
	mdMemory[offset] = data;
}

/**
 * Записывает 16-битное слово (data) в память или порт ввода-вывода Sega Mega Drive
 * в память или регистры Sega Mega Drive по адресу addr, предварительно меняя местами
 * старший и младший байты для совместимости архитектур.
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать (слово)
 */
void MD_memoryWriteW(unsigned long addr, unsigned int data) {
	unsigned int offset = (unsigned int) (addr & 0x001FFF) >> 1;
	unsigned int newData = data << 8 | data >> 8;
	mdMemoryW[offset] = newData;
}

/**
 * Записывает 32-битное двойное слово (data) в память или порты Sega Mega Drive по адресу addr,
 * предварительно разворачивая порядок всех четырёх байтов из формата PC (Little-Endian) в формат Mega Drive / Motorola 68000 (Big-Endian).
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать (двойное слово)
 */
void MD_memoryWriteL(unsigned long addr, unsigned long data) {
	unsigned int offset = (unsigned int) (addr & 0x001FFF) >> 2;
	unsigned long newData = (data & 0xFF000000) >> 24 | (data & 0x00FF0000) >> 8
			| (data & 0x0000FF00) << 8 | (data & 0x000000FF) << 24;
	mdMemoryL[offset] = newData;
}

/**
 * Считывает один байт из памяти или порта ввода-вывода Sega Mega Drive по указанному 24-битному адресу addr,
 * используя текущее 8-килобайтное окно доступа.
 *
 * addr - адрес в Sega Mega Drive
 */
unsigned char MD_memoryReadB(unsigned long addr) {
	unsigned int offset = (unsigned int) (addr & 0x001FFF);
	return mdMemory[offset];
}

/**
 * Запуск Sega Mega Drive части
 *
 * проверка запустили программу на TeraDrive или нет
 * инициализация части Sega Mega Drive если все же TeraDrive
 * запуск консольной части TeraDrive
 * Проверка готовности приставки к работе
 */
int MD_setup() {
	unsigned char i;

	printf("\nOK, what are we working with here...\n");
	for (i = 0; i < 7; i++) {
		// проверем а это вообзе TeraDrive
		if (pcBIOS[i] != biosVersion[i]) {
			printf("This ain't no TeraDrive. It ain't no country club either.\n");
			return 0;
		}
	}

	printf("\nSet TeraDrive registers...\n");

	// инициализация
	MD_init();

	printf("Commence Blast Processing...\n");

	// включаем приставку
	MD_boot68K();

	printf("...Blast Processing... ");
	for (i = 6; i > 0; i--) {
		printf("\b%u", i - 1);
		delay(1000);
	}

	printf("\b\n");

	// Если после 6 секунд ожидания бит 0x20 всё ещё равен 0, значит процессор 68000 завис
	// или не смог стартовать. Программа выводит сообщение об ошибке
	if (!(inp(0x1165) & 0x20)) {
		printf("The 68000 didn't wake up. Is there a cartridge in the slot?");
		return 0;
	}

	printf("All systems nominal..\n");

	// Включаем аппаратный доступ к 8-килобайтному окну памяти Sega Mega Drive со стороны процессора PC (80286)
	MD_enableWindow();

	// Настраиваем указатели в оперативной памяти PC на фактический сегмент
	MD_setBase(inp(0x1162));

	printf("MD memory visible at %04X:%04X-%04X:%04X\n\n", FP_SEG(mdMemory),
			FP_OFF(mdMemory), FP_SEG(mdMemory), FP_OFF(mdMemory) + 0x1FFF);

	// инициализация контроллеров
	MD_updateWindow(CONTROLLER1_DATA);
	MD_updateWindow(CONTROLLER2_DATA);
	MD_memoryWriteW(Z80_BUSREQ, 0x0100);
	MD_memoryWriteB(CONTROLLER1_CONTROL, 0x40);
	MD_memoryWriteB(CONTROLLER1_DATA, 0x40);
	MD_memoryWriteB(CONTROLLER2_CONTROL, 0x40);
	MD_memoryWriteB(CONTROLLER2_DATA, 0x40);
	MD_memoryWriteW(Z80_BUSREQ, 0x0000);

	// стартуем VDP отправляя команды из массива VDP_SETUP и выбираем палитры, загружаем шрифты
	MD_startVDP();

	return 1;
}

/**
 * SEGA выводит картинку через RGB - D-SUB?
 *
 * return 1 -да через D-SUB RGB, 0 - нет через A/V COMPOSITE
 */
unsigned char MD_isRGB() {
	return inp(0x1165) & 0x04;
}

/**
 * отправляет  порт управления VDP (VDP_CONTROL) команды из массива VDP_SETUP
 * устанавливает палитру
 * загружает в VDP шрифты
 * Включает экран - вывод через композит
 */
void MD_startVDP() {
	unsigned int i;
	unsigned char thisChar;
	unsigned long thisVDPLong;

	// Initial settings
	MD_updateWindow(VDP_CONTROL);
	for (i = 0; i < VDP_SETUP_COUNT; i++) {
		MD_memoryWriteW(VDP_CONTROL, 0x8000 | i << 8 | VDP_SETUP[i]);
	}

	// Устанавливаем палитру
	MD_memoryWriteL(VDP_CONTROL, VDP_COLOUR_0_REG);
	MD_memoryWriteW(VDP_DATA, VDP_COLOUR_0);
	MD_memoryWriteL(VDP_CONTROL, VDP_COLOUR_1_REG);
	MD_memoryWriteW(VDP_DATA, VDP_COLOUR_1);
	MD_memoryWriteL(VDP_CONTROL, VDP_COLOUR_2_REG);
	MD_memoryWriteW(VDP_DATA, VDP_COLOUR_2);
	MD_memoryWriteL(VDP_CONTROL, VDP_COLOUR_3_REG);
	MD_memoryWriteW(VDP_DATA, VDP_COLOUR_3);
	MD_memoryWriteL(VDP_CONTROL, VDP_COLOUR_15_REG);
	MD_memoryWriteW(VDP_DATA, VDP_COLOUR_15);

	MD_memoryWriteL(VDP_CONTROL, VDP_VRAM);

	// Загрузка шрифта в VRAM
	for (i = 0; i < 768; i++) {
		thisChar = font[i];

		// 8 бит -> 4 ита например b10010110 -> 0xF00F0FF0;
		thisVDPLong = byteToDword(thisChar);
		MD_memoryWriteL(VDP_DATA, thisVDPLong);
	}

	// команда записи в регистр, Mode Set Register #2
	// бит 6 = 1 - Включает экран (Display Enable)
	// бит 5 = 0 - Отключает прерывания по вертикальной развертке (V-Blank interrupts).
	// бит 4 = 0 - Отключает прямой доступ к памяти (DMA).
	// бит 3 = 0 - Устанавливает вертикальное разрешение 224 пикселя (стандарт NTSC)
	// бит 2 = 1 - Включает режим работы Mega Drive (Mode 5)
	MD_memoryWriteW(VDP_CONTROL, VDP_ENABLE_SCREEN);
}

/**
 * Загрузить шрифт из файла font.bin в оперативку (массив font)
 */
unsigned char MD_loadfont() {
	unsigned int i;
	long fileSize;
	FILE *fontFb;
	char fontByte;

	fontFb = fopen(FONT_FILE, "r");
	if (fontFb == NULL)
		return 1;
	fseek(fontFb, 0L, SEEK_END);
	fileSize = ftell(fontFb);
	rewind(fontFb);

	printf("Load the font %s (%u bytes) ", FONT_FILE, fileSize);

	if (fontFb != NULL) {
		for (i = 0; i < fileSize; i++) {
			fread(&fontByte, 1, 1, fontFb);
			font[i] = fontByte;
			if (i % 100 == 0) {
				printf(".");
			}
		}
		fclose(fontFb);
		printf("\n");
	} else {
		printf("Couldn't open %s. Bummer", FONT_FILE);
		return 0;
	}

	return 1;
}

/**
 * Вывести текст через VDP SEGA TeraDrive на экран
 *
 * x - координата x
 * y - координата y
 * text -текст что выводим
 * len - количество символов
 */
void MD_print(unsigned char x, unsigned char y, char *text, unsigned int len) {
	unsigned int i;
	unsigned long j;
	unsigned long thisVDPLong;
	unsigned int thisVDPInt;
	unsigned char thisLinePos = 0;

	unsigned int offset = x * 2 + y * 128;

	MD_saveWindow();
	MD_updateWindow(VDP_CONTROL);

	for (i = 0; i < len; i++) {
		j = 0xC000 + offset + (i * 2);

		if (text[i] == 0x0A) {
			offset += (63 - (thisLinePos)) * 2;
			thisLinePos = 0;
		} else {
			thisVDPLong = VDP_VRAM | ((j & 0x3FFF) << 16)
					| ((j & 0xC000) >> 14);
			MD_memoryWriteL(VDP_CONTROL, thisVDPLong);
			MD_memoryWriteW(VDP_DATA, 0x0000 | (unsigned int) (text[i] - 32));
			thisLinePos++;
		}

	}
	MD_restoreWindow();
}

/**
 * сотояние нажатых кнопок на контролере
 *
 * portAddr - CONTROLLER1_DATA - с первого контролера
 * 	          CONTROLLER1_DATA - с второго контролера
 */
unsigned char MD_readController(unsigned long portAddr) {
	unsigned char result = 0, result2 = 0;

	MD_saveWindow();
	MD_updateWindow(portAddr);

	MD_memoryWriteB(portAddr, 0x40);
	inp(0x80);
	inp(0x80);
	result = ~MD_memoryReadB(portAddr);

	MD_memoryWriteB(portAddr, 0x00);
	inp(0x80);
	inp(0x80);
	result2 = ~MD_memoryReadB(portAddr);

	MD_restoreWindow();

	return ((result & 0x3F) | ((result2 & 0x30) << 2));
}

/**
 * Вывод SEGA VDP через VGA - В-DSUB
 */
void MD_setOutVGA() {
	outp(0x1164, inp(0x1164) & ~0x04);
}

/**
 * Вывод SEGA VDP через A/V - COMPOSITE (тюльпаны)
 */
void MD_setOutComposite() {
	outp(0x1164, inp(0x1164) | 0x04);
}

/**
 *  Захват шины Z80
 */
int Z80_requestBus() {
	MD_updateWindow(Z80_BUSREQ);
	MD_memoryWriteB(Z80_BUSREQ, 0x01);
	/* Ждем, пока Z80 освободит шину (бит 0 по адресу A11100 станет равен 0) */
	busTimeout = 100;
	while ((MD_memoryReadB(Z80_BUSREQ) & 0x01) && busTimeout > 0) {
		busTimeout--;
	}

	/* 1 — захватили, 0 — таймаут */
	return (busTimeout != 0);
}

/**
 * Освобождение шины Z80
 */
void Z80_releaseBus() {
	MD_updateWindow(Z80_BUSREQ);
	MD_memoryWriteB(Z80_BUSREQ, 0x00);
}

/**
 * Возвращае состояние портов как были до запуска программы
 * и вывод переводим на вывод VGS в текстовый 80x25
 */
void MD_shutdown() {
    // 1. Возвращаем исходные значения системных портов TeraDrive
    outp(0x1166, orig_1166);
    outp(0x1167, orig_1167);
    outp(0x1163, orig_1163);
    outp(0x1164, orig_1164);
    outp(0x1160, orig_1160);

    // 2. Сбрасываем видеорежим через BIOS (INT 10h, режим 03h — стандартный текстовый 80x25)
    // Это заставит видеоконтроллер TeraDrive корректно переключить синхронизацию обратно на PC/VGA
    union REGS regs;
    regs.h.ah = 0x00;
    regs.h.al = 0x03;
    int86(0x10, &regs, &regs);
}
