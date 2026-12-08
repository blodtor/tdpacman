// Порт управления VDP (запись регистров и выбор адресов VRAM/CRAM)
#define VDP_CONTROL 0xC00004

// Порт данных VDP (запись/чтение пикселей, палитры и тайлов)
#define VDP_DATA 0xC00000

// Количество конфигурационных регистров VDP (с #0 по #23)
#define VDP_SETUP_COUNT 24

// Команда для регистра #1: включить экран (бит 6) и режим MD Mode 5 (бит 2)
#define VDP_ENABLE_SCREEN 0x8144

// Команда выбора цвета #0 в CRAM (прозрачный / цвет фона экрана)
#define VDP_COLOUR_0_REG  0xC0000000

// Команда выбора цвета #1 в CRAM (смещение 0x02)
#define VDP_COLOUR_1_REG  0xC0020000

// Команда выбора цвета #2 в CRAM (смещение 0x04)
#define VDP_COLOUR_2_REG  0xC0040000

// Команда выбора цвета #3 в CRAM (смещение 0x06)
#define VDP_COLOUR_3_REG  0xC0060000

// Команда выбора цвета #15 в CRAM (смещение 0x1E = 30, используется для шрифта)
#define VDP_COLOUR_15_REG 0xC01E0000

// Значения цветов в 9-битном формате Mega Drive -BGR, четные значения от 0 до E

// Синий цвет фона (B=3)
#define VDP_COLOUR_0  0x0300

// Желтый цвет (G=6, R=6, B=0)
#define VDP_COLOUR_1  0x0066

// Бирюзовый / голубой цвет (B=6, G=6, R=0)
#define VDP_COLOUR_2  0x0660

// Красный цвет (R=6, G=0, B=0)
#define VDP_COLOUR_3  0x0006

// Желтый цвет текста для вывода символов через MD_print (G=6, R=6, B=0)
#define VDP_COLOUR_15 0x0066

// Базовая битовая маска команды записи в видеопамять (VRAM Write)
#define VDP_VRAM 0x40000000

// Запрос шины Z80 (запись 0x01 запрашивает шину, 0x00 освобождает)
#define Z80_BUSREQ		0xA11100

// Управление сбросом Z80
#define Z80_RESET 		0xA11200

// Начало выделенной оперативной памяти Z80 (8 КБ: с 0xA00000 по 0xA01FFF)
#define Z80_RAM_ADDR    0xA00000

// Порт данных 1-го контроллера (чтение кнопок и управление линией TH)
#define CONTROLLER1_DATA 0xA10003

// Порт данных 2-го контроллера (чтение кнопок и управление линией TH)
#define CONTROLLER2_DATA 0xA10005

// Регистр направления пинов 1-го контроллера (0x40 настраивает пин TH на вывод)
#define CONTROLLER1_CONTROL 0xA10009

// Регистр направления пинов 2-го контроллера (0x40 настраивает пин TH на вывод)
#define CONTROLLER2_CONTROL 0xA1000B

// файл с шрифтами
#define FONT_FILE "font.bin"

/**
 * Инициализвция сеговкой части TeraDrive
 */
void MD_init();

/**
 *  Отправляет команду 0x81 (10000001b) в системный порт управления 0x1164, чтобы снять сигнал аппаратного сброса (Reset)
 *  с процессора Motorola 68000 и запустить консольную часть Sega Mega Drive.
 */
void MD_boot68K();

/**
 * Включает аппаратный доступ к 8-килобайтному окну памяти Sega Mega Drive со стороны процессора PC (80286),
 * устанавливая второй бит (0x02) в системном порту управления памятью 0x1163.
 */
void MD_enableWindow();

/**
 * переключает аппаратное 8-килобайтное окно моста TeraDrive на нужный участок 24-битного адресного пространства Sega Mega Drive,
 * записывая старшую и младшую части адреса в порты 0x1167 и 0x1166.
 *
 * addr - адрес на основе которого вычисляем участок 24-битного адресного пространства Sega Mega Driv для переключения окна
 */
void MD_updateWindow(long addr);

/**
 * Запоминает текущее положение 8-килобайтного окна памяти Mega Drive
 */
void MD_saveWindow();

/**
 *  Возвращает 8-килобайтное окно доступа к памяти Mega Drive в сохранённое ранее положение,
 *  если во время работы вспомогательной функции оно было переключено на другой адрес.
 */
void MD_restoreWindow();

/**
 *  Настраивает дальние (far) указатели в оперативной памяти PC на фактический сегмент,
 *  в котором аппаратный мост TeraDrive открыл 8-килобайтное окно доступа к Mega Drive.
 *
 *  base - старший байт сегмента окна (например, 0xCE для стандартного сегмента CE00h, или 0xCA / 0xD0, если в
 *          BIOS Setup или перемычками TeraDrive выбран другой свободный блок в верхней памяти UMA).
 */
void MD_setBase(unsigned char base);

/**
 * Записывает один байт (data) в память или порт ввода-вывода Sega Mega Drive
 * по указанному 24-битному адресу addr, используя текущее 8-килобайтное окно доступа.
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать (байт)
 */
void MD_memoryWriteB(unsigned long addr, unsigned char data);

/**
 * Записывает 16-битное слово (data) в память или порт ввода-вывода Sega Mega Drive
 * в память или регистры Sega Mega Drive по адресу addr, предварительно меняя местами
 * старший и младший байты для совместимости архитектур.
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать (слово)
 */
void MD_memoryWriteW(unsigned long addr, unsigned int data);

/**
 * Записывает 32-битное двойное слово (data) в память или порты Sega Mega Drive по адресу addr,
 * предварительно разворачивая порядок всех четырёх байтов из формата PC (Little-Endian) в формат Mega Drive / Motorola 68000 (Big-Endian).
 *
 * addr - адрес в Sega Mega Drive
 * data - данные которые надо передать (двойное слово)
 */
void MD_memoryWriteL(unsigned long addr, unsigned long data);

/**
 * Считывает один байт из памяти или порта ввода-вывода Sega Mega Drive по указанному 24-битному адресу addr,
 * используя текущее 8-килобайтное окно доступа.
 *
 * addr - адрес в Sega Mega Drive
 */
unsigned char MD_memoryReadB(unsigned long addr);

/**
 * Запуск Sega Mega Drive части
 *
 * проверка запустили программу на TeraDrive или нет
 * инициализация части Sega Mega Drive если все же TeraDrive
 * запуск консольной части TeraDrive
 * Проверка готовности приставки к работе
 */
int MD_setup();

/**
 * SEGA выводит картинку через RGB - D-SUB?
 *
 * return 1 -да через D-SUB RGB, 0 - нет через A/V COMPOSITE
 */
unsigned char MD_isRGB();

/**
 * отправляет  порт управления VDP (VDP_CONTROL) команды из массива VDP_SETUP
 * устанавливает палитру
 * загружает в VDP шрифты
 * Включает экран - вывод через композит
 */
void MD_startVDP();

/**
 * Загрузить шрифт из файла font.bin в оперативку (массив font)
 */
unsigned char MD_loadfont();

/**
 * Вывести текст через VDP SEGA TeraDrive на экран
 *
 * x - координата x
 * y - координата y
 * text -текст что выводим
 * len - количество символов
 */
void MD_print(unsigned char x, unsigned char y, char* text, unsigned int len);

/**
 * сотояние нажатых кнопок на контролере
 *
 * portAddr - CONTROLLER1_DATA - с первого контролера
 * 	          CONTROLLER1_DATA - с второго контролера
 */
unsigned char MD_readController(unsigned long portAddr);


/**
 * Вывод SEGA VDP через VGA - В-DSUB
 */
void MD_setOutVGA();


/**
 * Вывод SEGA VDP через A/V - COMPOSITE (тюльпаны)
 */
void MD_setOutComposite() ;

/**
 *  Захват шины Z80
 */
int Z80_requestBus();

/**
 * Освобождение шины Z80
 */
void Z80_releaseBus();

/**
 * Возвращае состояние портов как были до запуска программы
 * и вывод переводим на вывод VGS в текстовый 80x25
 */
void MD_shutdown();
