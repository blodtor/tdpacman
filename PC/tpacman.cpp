/**
 Super TeraDrive Pac-Man v1.0
 реализация Pac-Man под DOS для SEGA TeraDrive (IBM PC Intel 80286)

 Из Linux, консольная версия для SEGA TeraDrive собирается так:
 > make tpacman.exe

 Для DOS собирается в Windows 10 с помащью Open Watcom 1.9 - http://www.openwatcom.org/
 скачать open-watcom-c-win32-1.9.exe можно тут https://sourceforge.net/projects/openwatcom/files/open-watcom-1.9/

 Из консоли в DOS можно запустить так:
 > tpacman.exe

 Из консоли в linux так:
 > dosbox-x -conf tera-drive-linux.conf
 > tpacman.exe

 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <time.h>
#include <errno.h>

// DOS
#include <dos.h>      	// gettime
#include <conio.h>    	// kbhit
#include <graph.h>    	// 2D graphics 
#include <malloc.h>   	// malloc / free 
#include <bios.h>     	// mTCP keybord handlers
#include <io.h>       	// open file

#include "md.h"
#include "music.h"

// скорость перехода pacman с одной клетки на другую в милисекундах
const long PACMAN_SPEED = 150L;
// скорость перехода pacGirl с одной клетки на другую в милисекундах
const long PACGIRL_SPEED = 150L;
// скорость перехода Красного призрака с одной клетки на другую в милисекундах
const long RED_SPEED = 150L;
// Еда
const char FOOD = '.';
// Поверап позваляющий есть призраков
const char POWER_FOOD = '*';
// Стена лаберинта
// const char WALL = '#';
// Дверь в комнату призраков
const char DOOR = '-';
// Ни кем не занятая клетка
const char EMPTY = ' ';
// Pac-Man
const char PACMAN = 'O';
// Pac Girl
const char PACGIRL = 'Q';
// Красный призрак (SHADOW или BLINKY)
const char RED = '^';
// Красный призрак когда его можно съесть (SHADOW или BLINKY)
const char SHADOW = '@';
// Вишня
const char CHERRY = '%';
// Время через которое появляеться вишня
const long CHERRY_TIME = 30000L;
// время через которое RED перестает быть съедобным
const long RED_TIME = 20000L;
// количество очков за поедание вишни
const int SCORE_CHERY_BONUS = 200;
// количество очков за поедание POWER_FOOD
const int SCORE_POWER_BONUS = 25;
// количество очков за поедание RED
const int SCORE_RED_EAT = 50;

// значение двери (используется клиентом 2-го игрока)
// (используется клиентом 2-го игрока при сетевом взаимодействии)
char doorVal = DOOR;
// значение для черешни
// (используется клиентом 2-го игрока при сетевом взаимодействии)
char cherryVal = EMPTY;

// есть ли соединение
// 1 - сетевое соединение между сервером 1го игрока
//     и клиентом 2го игрока - разорвано
// 0 - сетевое соединение между сервером 1го игрока
//     и клиентом 2го игрока - создано и работает
int connectionLost = 1;

// текущие координаты PACMAN
int pacmanX = 14;
int pacmanY = 17;

// текущие координаты PACGIRL
int pacGirlX = 17;
int pacGirlY = 3;

// последний спрайт pacman
int pacmanSprite = 1;

// последний спрайт pacGirl
int pacGirlSprite = 1;

// направление движение PACMAN
int dx = 0;
int dy = 0;

// направление движение PACGIRL
int dxPacGirl = 0;
int dyPacGirl = 0;

// старые координаты PACMAN
int oldX = pacmanX;
int oldY = pacmanY;

// старые координаты PACGIRL
int oldPacGirlX = pacGirlX;
int oldPacGirlY = pacGirlY;

// направление движения RED (SHADOW или BLINKY)
int dxRed = 1;
int dyRed = 0;

// координаты RED (SHADOW или BLINKY)
int redX = 21;
int redY = 10;

// последний спрайт RED
int redSprite = 1;

// 1 - RED в режиме охоты
// 0 - PACMAN съел POWER_FOOD и RED сейчас съедобен
int redFlag = 1;

// время когда RED стал съедобным последний раз
long redTime = 0;

// 1 - Вишня есть
// 0 - Вишни нет
int cherryFlag = 0;

// надо перерисовать черешню
int refreshCherry = 0;

// x координата черешни
int cherryX = 15;
// y координата черешни
int cherryY = 10;

// x координата двери
int doorX = 15;
// y координата двери
int doorY = 8;

// надо перерисовать дверь
int refreshDoor = 0;

// старые координаты RED (SHADOW или BLINKY)
int oldXRed = redX;
int oldYRed = redY;

// что лежит на клетке с RED (SHADOW или BLINKY)
char oldRedVal = FOOD;

// что лежит на клетке с PACGIRL
char oldPacGirlVal = FOOD;

// количество съеденных FOOD
int score = 1;

// бонус за съедание RED (SHADOW или BLINKY)
int redBonus = 0;

// бонус за съедание POWER_FOOD
int powerBonus = 0;

// бонус за съеденные вишни
int cherryBonus = 0;

// количество FOOD и POWER_FOOD которое нужно съесть чтоб выиграть
int foodToWIN = 0;

// время когда игру запустили
long startTime;

// время последнего обновления положения pacman
long pacmanLastUpdateTime;

// время поседнего обновления RED
long redLastUpdateTime;

// время последнего обновления положения pacGirl
long pacGirlLastUpdateTime;

// размер карты по x
#define MAP_SIZE_Y (23)
// размер карты по y
#define MAP_SIZE_X (32)

// карта занружается из файла MAP.TXT
char map[MAP_SIZE_Y][MAP_SIZE_X];

/**
 * Пример карты 
 = {
 "7888888888888895788888888888889",
 "4.............654.............6",
 "4*i220.i22220.l8d.i22220.i220*6",
 "4..............Q..............6",
 "4.i220.fxj.i22mxn220.fxj.i220.6",
 "4......654....654....654......6",
 "1xxxxj.65s220.l8d.222e54.fxxxx3",
 "555554.654...........654.655555",
 "555554.654.fxxj-fxxj.654.655555",
 "88888d.l8d.678d l894.l8d.l88888",
 "...........64  %  64..^........",
 "xxxxxj.fxj.61xxxxx34.fxj.fxxxxx",
 "555554.654.l8888888d.654.655555",
 "555554.654...........654.655555",
 "78888d.l8d.i22mxn220.l8d.l88889",
 "4.............654.............6",
 "4.i2mj.i22220.l8d.i22220.fn20.6",
 "4*..64.........O.........64..*6",
 "s20.ld.fxj.i22mxn220.fxj.ld.i2e",
 "4......654....654....654......6",
 "4.i2222y8z220.l8d.i22y8z22220.6",
 "4.............................6",
 "1xxxxxxxxxxxxxxxxxxxxxxxxxxxxx3",
 };
 */

/**
 * Количество изображений спрайтов загруженных для частой перерисовки
 */
#define IMAGES_SIZE (34)

/**
 * Изображение спрайтов 
 *
 * Спрайты заружаются из файлов:
 * S10.TXT - Спрайт вишни
 * S11.TXT - Спрайт для еды
 * S12.TXT - Спрайт для пустой клетки
 * S13.TXT - Спрайт для поверапа
 * S14.TXT - S22.TXT - Спрайты pac-man (И pac-girl)
 * S23.TXT - S30.TXT - Спрайты red (красный призрак)
 * S31.TXT - S32.TXT - Спрайты shadow (котороо можно есть)
 * S33.TXT - Спрайт двери
 * S34.TXT - S43.TXT - Спрайты pac-girl
 * 
 * W1.TXT - WZ.TXT - спрайты стен (НЕ ХРАНЯТСЯ В ЭТОЙ ПЕРЕМЕННОЙ)
 *
 * значения цветов в файлах спрайтов
 * 0  - черный цвет
 * 1  - синий цвет
 * 2  - зеленый цвет
 * 4  - красный цвет
 * 5  - пурпурный цвет
 * 6  - коричневый цвет
 * 7  - серый цвет      
 * 8  - желтый цвет (в DOS 14)
 * 9  - белый цвет  (в DOS 15)
 */
char *images[IMAGES_SIZE];

// переменная для отрисовки текстовой информации
// очки, бонусы, GAME OVER, YOU WINNER
char text[4];

// для ывода сколько точек белых съели их больше 256 поэтому
// храню в 3х счетчиках, ну и для вывода проще так
// единицы для съеденной еды
unsigned char food001 = 1;

// десятки для съеденной еды
unsigned char food010 = 0;

// сотни для съеденной еды
unsigned char food100 = 0;


// для вывода результата игры значение от 000 до 999
// единицы для итоговых очков
unsigned char score001 = 0;

// десятки для итоговых очков
unsigned char score010 = 0;

// сотни для итоговых очков
unsigned char score100 = 0;

/**
 * Количество видов стен загружаемых из файлов как спрайты
 */
#define WALL_SIZE (23)

// активная видео страница при запуске  
int old_apage;

// отображаемая видео страница  
int old_vpage;

// активная видео страница
int activePage = 0;

// флаг для определения запущено на SEGA TERA DRIVE - 1 или нет - 0
int isTeraDrive = 0;

// Длительность звука
int pcSpeakerSoundTicks = 0;

// Начальная частота звука
int pcSpeakerSoundFreq = 0;

// Шаг повышения / онижения частоты за кадр
int pcSpeakerSoundStep = 0;

// переключение звука между 2 съеденными объектами
// он чуть разный
int pcSpeakerToggle = 0;

/**
 * Ошибка при чтении файлов необходимых для DEMO
 */
#define ERROR_FILE_MESSAGE " is missing or something."

/**
 * Файл с vgm музыкой
 */
#define MUSIC_FILE "sonic.vgm"

/**
 * Это обязательо должно быть в программе иначе SEGA часть не заработает!
 */
const char* MAGICWORDS = "PRODUCED BY OR UNDER LICENSE FROM SEGA ENTERPRISES Ltd.\0";

// Регистр состояния ввода
// 16-битный аппаратный адрес порта ввода-вывода
// бит 0 (маска 0x01) — равен 1, когда электронный луч находится в фазе обратного хода
// (либо по горизонтали в конце каждой строки, либо по вертикали в конце кадра).
// бит 3 (маска 0x08) — равен 1 только во время вертикального обратного хода луча
// (когда отрисовка всего экрана завершена).
#define VGA_INPUT_STATUS 0x03DA


/**
 * вертикальная синхронизация
 */
void waitPcVsyncVGA() {
	// ждёт пока обратный ход луча монитора не закончится
	while(inp(VGA_INPUT_STATUS) & 0x08);
	// ждёт пока не начнётся обратный ход луча монитора
	while(!(inp(VGA_INPUT_STATUS) & 0x08));
}


/**
 * Включение звука заданной частоты (в Герцах) через порты PC Speaker
 *
 * freq - частота
 */
void onPcSpeakerSound(unsigned int freq) {
    unsigned int divisor;
    unsigned char status;

    if (freq == 0) return;

    // Частота кварца системного таймера PC равна 1193180 Гц
    divisor = (unsigned int)(1193180L / freq);

    // Настраиваем 2-й канал таймера (порт 0x43) в режим генератора меандра (0xB6)
    outp(0x43, 0xB6);
    // Младший байт делителя
    outp(0x42, (unsigned char)(divisor & 0xFF));
    // Старший байт делителя
    outp(0x42, (unsigned char)((divisor >> 8) & 0xFF));

    // Включаем динамик (устанавливаем биты 0 и 1 в порту 0x61)
    status = inp(0x61);
    if ((status & 0x03) != 0x03) {
        outp(0x61, status | 0x03);
    }
}

/**
 * Отключение звука через PС speaker
 */
void offPcSpeakerSound() {
    unsigned char status = inp(0x61);

    // Сбрасываем биты 0 и 1
    outp(0x61, status & 0xFC);
}

/**
 *  Настройки параметров звука через PС speaker когда что то съели
 */
void configurePcSpeakerSound() {
	// Длительность звука 5 кадров (около 70-80 мс)
    pcSpeakerSoundTicks = 5;

    if (pcSpeakerToggle == 0) {
    	// Начальная частота звука
        pcSpeakerSoundFreq = 320;
        // Шаг повышения частоты за кадр
        pcSpeakerSoundStep = 65;
        pcSpeakerToggle = 1;
    } else {
    	// Начальная частота
        pcSpeakerSoundFreq = 640;
        // Шаг понижения частоты за кадр
        pcSpeakerSoundStep = -65;
        pcSpeakerToggle = 0;
    }
}

/**
 * Проигрование звука через PС speaker
 * т.к. звук длится некоторое время и должен идти паралельно игре
 * вызываем КАЖДЫЙ КАДР после ожидания синхронизации луча монитора
 */
void playPcSpeakerSound() {
    if (pcSpeakerSoundTicks > 0) {
        onPcSpeakerSound(pcSpeakerSoundFreq);
        pcSpeakerSoundFreq += pcSpeakerSoundStep;
        pcSpeakerSoundTicks--;
        if (pcSpeakerSoundTicks == 0) {
        	// Выключаем спикер в конце звука
            offPcSpeakerSound();
        }
    }
}

/**
 * чтение из текстового файла массива
 * fileName - имя файла
 * buff - ссылка на массив куда будем читать
 * n - количество строк массива (сток в файле)
 * m - количество столбцов массива (столбцов в файле)
 */
int readMapFromFile(const char *fileName, char *buff, int n, int m) {
	FILE *fp;
	char s[33];

	fp = fopen(fileName, "r");
	if (fp != NULL) {
		for (int i = 0; i < n; i++) {
			if (fgets(s, m + 1, fp) != NULL) {
				s[m - 1] = '\0';
				strcpy(&buff[i * m], s);
			}
		}
		fclose(fp);
		return 1;
	}
	return 0;
}

/**
 * перевернуть строку
 * s - переворачиваемая строка
 */
void reverse(char s[]) {
	int i, j;
	char c;

	for (i = 0, j = strlen(s) - 1; i < j; i++, j--) {
		c = s[i];
		s[i] = s[j];
		s[j] = c;
	}
}

/**
 * преобразовать целое число в строку
 * n - число которое превращаем в строку
 * s - строка с результатом
 */
void itoa(int n, char s[]) {
	int i, sign;

	if ((sign = n) < 0) {
		n = -n;
	}

	i = 0;
	do {
		s[i++] = n % 10 + '0';
	} while ((n /= 10) > 0);

	if (sign < 0) {
		s[i++] = '-';
	}

	s[i] = '\0';
	reverse(s);
}

/**
 * Клетка по заданным координатам не стена (WALL)
 * y - координата Y на карте (map[][])
 * x - координата X на карте (map[][])
 * return 1 - не стена, 0 - стена
 */
int isNotWell(int y, int x) {
	if (map[y][x] == PACMAN || map[y][x] == PACGIRL || map[y][x] == RED
			|| map[y][x] == CHERRY || map[y][x] == FOOD
			|| map[y][x] == POWER_FOOD || map[y][x] == EMPTY
			|| map[y][x] == SHADOW) {
		return 1;

	}
	return 0;
}

/**
 * Клетка по заданным координатам не стена и не дверь (WALL, DOOR)
 * y - координата Y на карте (map[][])
 * x - координата X на карте (map[][])
 * return 1 - не стена и не дверь, 0 - стена или дверь
 */
int isNotWellOrDoor(int y, int x) {
	if (isNotWell(y, x) && map[y][x] != DOOR) {
		return 1;

	}
	return 0;
}


/**
 * DOS DOS DOS DOS DOS DOS DOS DOS DOS DOS DOS
 * Тут идут функции и переменные только для DOS
 */

// Нажата ли ctrl Break
volatile uint8_t ctrlBreakDetected = 0;

/**
 * DOS
 *
 * callback нажатия Сtrl+Break
 */
void __interrupt __far ctrlBreakHandler() {
	ctrlBreakDetected = 1;
}

/**
 * DOS
 *
 * callback нажатия Ctrl+C
 */
void __interrupt __far ctrlCHandler() {
	// Ничего не делаем
}

/**
 * DOS
 *
 * Установить разрешение 320 x 200 с 16 цетами 
 */
void setVideoMode_DOS() {
    // 320 x 200 16 colors
    _setvideomode(_MRES16COLOR); 
}

/** 
 * DOS
 *
 * Получить активную видео страницу  
 */
int getGetActivePage_DOS() {
    return _getactivepage();
}

/** 
 * DOS
 *
 * Получить отображаемую видео страницу  
 */
int getVisualPage_DOS() {
    return _getvisualpage();
}

/** 
 * DOS
 *
 * Установить назад видеорежим что был при старте
 */
void setBackStartVideoMode_DOS(int old_apage, int old_vpage) {
    _setactivepage(old_apage);
    _setvisualpage(old_vpage);
    _setvideomode(_DEFAULTMODE);

    printf("\n   Super TeraDrive Pac-Man v1.0 for DOS (SEGA TeraDrive Intel 80286)\n");
}

/**
 * DOS
 *
 * Нарисовать на экране спрайт из буфера
 * x - позиция по горизонтали
 * y - позиция по вертекали
 * n - размер массива по y (количество строк в файле)
 * m - размер массива по x (количество столбцов в файле)
 * buff - массив с данными из текстового файла
 */
void drawSprite(int x, int y, int n, int m, char *buff) {
   int dx = x*8;
   int dy = y*8;
   char txt[2];
   for(int i = 0; i < n; i++) {
	   for (int j=0; j < m; j++) {
		   txt[0] = buff[i * n + j + i]; 
		   txt[1] = '\0';
		   int val = atoi(txt);
		   if (val > 7) {
			   // желтый в файле 8 а на самам деле 14
			   // белый в файле 9 а на самом деле 15
			   val+=6;
		   } 
		   _setcolor(val);
		   _setpixel(dx+j, dy+i);
	   }

   }
}

/**
 * DOS
 * 
 * Нарисовать на экране картинку из файла
 * x - позиция по горизонтали
 * y - позиция по вертекали
 * n - размер массива по y (количество строк в файле)
 * m - размер массива по x (количество столбцов в файле)
 */
void drawImage(int x, int y, const char *fileName, int n, int m) {
	int k=m+1;
	char *b = new char[n*k];
	if (readMapFromFile(fileName, b, n, k)) {
		drawSprite(x, y, n, m, b);
	}
	delete b;
}

/**
 * DOS
 *
 * Прочитать спрайт из текстового файла
 * Нарисовать загруженную картинку
 * fileName - имя файла содержащего картинку в текстовом виде
 * sx - координата x (левый верхний угол спрайта) где будет отрисован спрайт для загрузки затем в память
 * sy - координата y (левый верхний угол спрайта) где будет отрисован спрайт для загрузки затем в память
 * n - количество строк в файле
 * m - количество столбцов в файле
 * return - картика содержащая спрайт из указанного файла
 *
 * функция так же меняет 
 */
char * getImage(int sx, int sy, const char *fileName, int n, int m) {
	int x = sx * 8;
	int y = sy * 8;
	drawImage(sx, sy, fileName, n, m);
	char *im = (char*) malloc(_imagesize(x, y, x+n, y+m));
	_getimage(x, y, x+n-1, y+m-1, im);
	return im;
}

/**
 * DOS
 *
 * Нарисовать только 1 объект с карты
 * i - строка в массиве карты
 * j - столбец в массиве карты
 */
void draw(int i, int j) {
    char val = map[i][j] ;
    int y=i*8-2;
    int x=j*8-2;

    if (val == PACMAN) {
        if (pacmanSprite == 1) {
            pacmanSprite = 2;
            if (dx < 0) {
                _putimage(x, y, images[5], _GPSET);
            } else if (dx > 0) {
                _putimage(x, y, images[7], _GPSET);
            } else if (dy < 0) {
                _putimage(x, y, images[9], _GPSET);
            } else if (dy > 0) {
                _putimage(x, y, images[11], _GPSET);
            } else {
                _putimage(x, y, images[4], _GPSET);
            }
        } else if (pacmanSprite == 2) {
            pacmanSprite = 3;
            if (dx < 0) {
                _putimage(x, y, images[6], _GPSET);
            } else if (dx > 0) {
                _putimage(x, y, images[8], _GPSET);
            } else if (dy < 0) {
                _putimage(x, y, images[10], _GPSET);
            } else if (dy > 0) {
                _putimage(x, y, images[12], _GPSET);
            } else {
                _putimage(x, y, images[4], _GPSET);
            }
        } else if (pacmanSprite == 3) {
            pacmanSprite = 1;
            _putimage(x, y,  images[4], _GPSET);
        }
    } else if (val == RED) {
        if (redSprite == 1) {
            redSprite = 2;
            if (dxRed < 0) {
            	_putimage(x, y,images[13], _GPSET);
            } else if (dxRed > 0) {
            	_putimage(x, y,images[15], _GPSET);
            } else if (dyRed > 0) {
            	_putimage(x, y,images[17], _GPSET);
            } else {
            	_putimage(x, y,images[19], _GPSET);
            }
        } else {
            redSprite = 1;
            if (dxRed < 0) {
            	_putimage(x, y,images[14], _GPSET);
            } else if (dxRed > 0) {
            	_putimage(x, y,images[16], _GPSET);
            } else if (dyRed > 0) {
            	_putimage(x, y,images[18], _GPSET);
            } else {
            	_putimage(x, y,images[20], _GPSET);
            }
        }
    } else if (val == PACGIRL) {
        if (pacGirlSprite == 1) {
        	pacGirlSprite = 2;
            if (dxPacGirl < 0) {
            	_putimage(x, y, images[25], _GPSET);
            } else if (dxPacGirl > 0) {
            	_putimage(x, y, images[27], _GPSET);
            } else if (dyPacGirl < 0) {
            	_putimage(x, y, images[29], _GPSET);
            } else if (dyPacGirl > 0) {
            	_putimage(x, y, images[31], _GPSET);
            } else {
            	_putimage(x, y, images[24], _GPSET);
            }
        } else if (pacGirlSprite == 2) {
        	pacGirlSprite = 3;
            if (dxPacGirl < 0) {
            	_putimage(x, y, images[26], _GPSET);
            } else if (dxPacGirl > 0) {
            	_putimage(x, y, images[28], _GPSET);
            } else if (dyPacGirl < 0) {
            	_putimage(x, y, images[30], _GPSET);
            } else if (dyPacGirl > 0) {
            	_putimage(x, y, images[32], _GPSET);
            } else {
            	_putimage(x, y, images[24], _GPSET);
            }
        } else if (pacGirlSprite == 3) {
        	pacGirlSprite = 1;
			if (dxPacGirl != 0) {
				_putimage(x, y,  images[24], _GPSET);
			} else {
				_putimage(x, y,  images[33], _GPSET);
			}
        }
    } else if (val == SHADOW) {
        if (redSprite == 1) {
            redSprite = 2;
            _putimage(x, y, images[21], _GPSET);
        } else {
            redSprite = 1;
            _putimage(x, y, images[22], _GPSET);
        }
    } else if (val == FOOD) {
    	_putimage(x, y, images[1], _GPSET);
    } else if (val == EMPTY) {
    	_putimage(x, y, images[2], _GPSET);
    } else if (val == POWER_FOOD) {
    	_putimage(x, y, images[3], _GPSET);
    } else if (val == CHERRY) {
    	_putimage(x, y, images[0], _GPSET);
    } else if (val == DOOR) {
    	_putimage(x, y, images[23], _GPSET);
    }
}

/**
 * DOS
 *
 * Загрузить спрайты и нарисовать всю карту
 */
void drawMap() {
	// массив куда загрузим спрайты стен
	char * walls[WALL_SIZE];
	// ключи по которым ищем загруженую в память стену
	char wkeys[WALL_SIZE];

	// координаты где будет рисоваться спрайт чтоб затем его скопировать в память
	// после этого спрайт будет рисоваться из памяти сразу весь
	int sx = 0;
	int sy = 0;
	
	// S__.TXT содержит текстуры для персонажей и объектов что перересовываются
	// например S10.TXT, S22.TXT
	char t[8] = "S__.TXT";
	// буфер для преобразования строк
	char s[3];
	
	// загружаем изображения объектов чо могут перерисовыватся во время игры
	for (int i=0; i < IMAGES_SIZE; i++) {
		// имена файлов 2х значные и начинаются с S10.TXT
		itoa(i+10, s);
		
		// заменяем '__' на цифры
		t[1]=s[0];
		t[2]=s[1];
		
		// запоминаем избражение, из файла t, размеом 14 на 14
		images[i] = getImage(sx, sy, t, 14, 14);
		
		sx+=2;
		if (sx > MAP_SIZE_X) {
			sx = 0;
			sy+=2;
		}
	}

    // переключаюсь на другую активную страницу (хотя можно просто очистить экран)
	activePage = 1;
	_setactivepage(activePage);
    _setvisualpage(activePage);
	
	
	// заполняем массив ключей нулями
	bzero(wkeys, WALL_SIZE);
	
    // W_.TXT содержат текстуры картинок стен лаберинта 
	// например W0.TXT, WL.TXT
	strcpy(t, "W_.TXT");
    
	// рисуем объекты карты которые не перерисовываются или перерисовыатся редко
	char v;
    for (int i=0, y=0; i<MAP_SIZE_Y; i++, y=i*8) {
        for (int j=0, x=0; j<MAP_SIZE_X-1 ; j++, x=j*8) {
        	v = map[i][j];
			if (v == FOOD) {
				// рисуем на карте еду
            	_putimage(x-2, y-2, images[1], _GPSET);
            } else if (v == POWER_FOOD) {
				// рисуем на карте поверапы
            	_putimage(x-2, y-2, images[3], _GPSET);
            } else if (!isNotWellOrDoor(i, j)) {
				// рисуем на карте стены
				// ищем загружен ли уже спрайт или надо из файла прочитать и отрисовать
				for (int k=0; k < WALL_SIZE; k++) {
					if (wkeys[k] == v) {
						// спрайт загружен, нужно просто отрисовать
						_putimage(x, y, walls[k], _GPSET);
						break; 
					} else if (wkeys[k] == 0) {
						// спрайт не загружен, нужно загрузить из файла и отрисовать
						// запоминаем позицию куда загрузим в память спрайт
						wkeys[k] = v;		
						// заменяем в "W_.TXT" символ '_' на символ прочитанный из карты
						t[1] = v;
						// ресуем избражение из файла t, в позиции j, i размером 8 на 8 и запоминаем в массив walls
						walls[k] = getImage(j, i, t, 8, 8);
						break;
					}
				}
			}
        }
    }

    draw(doorY, doorX);
    draw(cherryY, cherryX);
    draw(redY, redX);
	draw(pacmanY, pacmanX);
	draw(pacGirlY, pacGirlX);
	
	// удаляем из памяти все стены т.к. их повторно не отрисовываем
	for(int i=0; i < WALL_SIZE; i++) {
		free(walls[i]);
	}
}

/** 
 * DOS 
 *
 * Перерисовать карту в графическом режиме
 */
void draw_DOS() {
    _setactivepage(activePage);
    _setvisualpage(activePage);

    drawMap();
}

/**
 * DOS
 *
 * обновить только поменявшиеся объекты на карте
 */
void refresh_DOS() {
    if (refreshDoor) {
        draw(doorY, doorX);
		if (map[doorY][doorX] != DOOR) {
			refreshDoor = 0;
		}
    }
	
    if (refreshCherry) {
        draw(cherryY, cherryX);
		if (map[cherryY][cherryX] != CHERRY) {
				refreshCherry = 0;
		}
    }

    if (oldXRed != redX || oldYRed != redY) {
        draw(oldYRed, oldXRed);
        draw(redY, redX);
    }

    if (oldX != pacmanX || oldY != pacmanY) {
        draw(oldY, oldX);
        draw(pacmanY, pacmanX);
    }

    if (oldPacGirlX != pacGirlX || oldPacGirlY != pacGirlY) {
        draw(oldPacGirlY, oldPacGirlX);
        draw(pacGirlY, pacGirlX);
    }

    // TODO понять где не стираю для этой координаты
    if (map[cherryY-1][cherryX] != EMPTY) {
		map[cherryY-1][cherryX] = EMPTY;
		draw(cherryY-1, cherryX);
    }
}

/**
 * DOS
 *
 * текущее время в милисекундах
 */
long current_timestamp() {
	struct dosdate_t date;
    struct dostime_t time;

    // получить текущую дату
    _dos_getdate(&date);
    // получить текущее время
    _dos_gettime(&time);
    // вычисляем милисекунды
    long milliseconds = date.day * 34560000L + time.hour * 1440000L + time.minute * 60000L + time.second * 1000L + time.hsecond * 10L;

    return milliseconds;
}

/**
 * DOS
 *
 * удалить объекты спрайтов из памяти
 */
void freeImages() {
	for(int i=0; i < IMAGES_SIZE;i++) {
		free(images[i]);
	}
}

/**
 * END DOS END DOS END DOS END DOS END DOS END DOS END DOS END DOS  
 */

/**
 * Перерисовать Карту (map[][]), PACMAN, Призраков
 */
void showMap() {
	draw_DOS();
}

/**
 * Перерисовать только нужные объекты
 */
void refreshMap() {
	refresh_DOS();
}

/**
 * Корректировка координат PACMAN или Призрака
 * если вышел за поле (появление с другой стороны поля)
 * x - координата по X на карте (map[][])
 * y - координата по y на карте (map[][])
 * значение передаются по ссылке, по этому они меняются
 */
void moveBound(int *x, int *y) {
	if (*x < 0) {
		*x = MAP_SIZE_X - 2;
	} else if (*x > MAP_SIZE_X - 2) {
		*x = 0;
	}

	if (*y < 0) {
		*y = MAP_SIZE_Y - 1;
	} else if (*y > MAP_SIZE_Y - 1) {
		*y = 0;
	}
}

/**
 * Открыть двери к вишне и дому призраков
 */
void openDoors() {
	map[doorY][doorX] = EMPTY;
	cherryFlag = 1;
	map[cherryY][cherryX] = CHERRY;
	refreshCherry = 1;
	refreshDoor = 1;
}

/**
 * Закрыть двери к дому призраков
 * если вишню не съел PACMAN она появится еще
 */
void closeDoors() {
	map[doorY][doorX] = DOOR;
	cherryFlag = 0;
	refreshDoor = 1;
}

/**
 * Проиграл ли PACMAN или он мог съесть призрака
 */
int pacmanLooser() {
	// Если RED и PACMAN на одной клетке поля
	if (redY == pacmanY && redX == pacmanX) {
		// RED не съедобен
		if (redFlag) {
			// Конец игры - PACMAN съеден
			map[pacmanY][pacmanX] = RED;
			return 1;
		} else {
			// RED съедобен в данный момент
			// Отправляем его в дом Приведений
			redY = 10;
			redX = 15;
			// бездвиживаем
			dyRed = 0;
			dxRed = 0;
			// закрываем дверь в дом привидений
			closeDoors();
			// отображаем RED на карте как съедобного
			map[redY][redX] = SHADOW;
			// даем бонус за то что RED съели
			redBonus += SCORE_RED_EAT;
			// проверяем что пакмен съел вместе с RED
			if (oldRedVal == FOOD) {
				// еду
				score++;
			} else if (oldRedVal == POWER_FOOD) {
				// поверап
				score++;
				powerBonus += SCORE_POWER_BONUS;
				// обнавляем время когда RED стал съедобным
				redTime = current_timestamp();
			} else if (oldRedVal == CHERRY) {
				// вишню
				cherryBonus += SCORE_CHERY_BONUS;
			}

			oldRedVal = EMPTY;
		}
	} else if (redY == pacGirlY && redX == pacGirlX) {
		// проверяем что Pac-Girl съела на месте RED
		if (oldRedVal == FOOD) {
			// еду
			score++;
		} else if (oldRedVal == POWER_FOOD) {
			// поверап
			score++;
			powerBonus += SCORE_POWER_BONUS;
			// обнавляем время когда RED стал съедобным
			redTime = current_timestamp();
			// RED становится съедобным
			redFlag = 0;
		} else if (oldRedVal == CHERRY) {
			// вишню
			cherryBonus += SCORE_CHERY_BONUS;
		}

		oldRedVal = EMPTY;
	}
	return 0;
}

/**
 *  Запомнить видеорежим для DOS
 */
void videoMode() {
	setVideoMode_DOS();

	old_apage = getGetActivePage_DOS();
	old_vpage = getVisualPage_DOS();
}

/**
 * Вернуть видеорежим
 * выгрузить картинки из памяти
 */
void setBackStartVideoMode(int old_apage, int old_vpage) {
	// вернуть старый видеорежим
	setBackStartVideoMode_DOS(old_apage, old_vpage);
	// выгрузить из памяти спрайты
	freeImages();
}

/**
 * Начальные настройки по карте
 * 1. Время начала игры
 * 2. Определяем количество очков для победы
 * 3. Начальное положение персонажей
 */
void init() {
	// запоминаем время начала игры
	startTime = current_timestamp();

	pacmanLastUpdateTime = startTime;
	redLastUpdateTime = startTime;
	pacGirlLastUpdateTime = startTime;
	redTime = startTime;

	// загружаем из файла карту уровня
	readMapFromFile("MAP.TXT", &map[0][0], MAP_SIZE_Y, MAP_SIZE_X);

	for (int i = 0; i < MAP_SIZE_Y; i++) {
		for (int j = 0; j < MAP_SIZE_X; j++) {

			// надо съесть поверапы и всю еду
			if (map[i][j] == FOOD || map[i][j] == POWER_FOOD) {
				// сколько очков нужно для выигрыша
				foodToWIN++;
			} else if (map[i][j] == PACMAN) {
				pacmanY = i;
				pacmanX = j;
				foodToWIN++;
			} else if (map[i][j] == RED) {
				redY = i;
				redX = j;
				foodToWIN++;
			} else if (map[i][j] == PACGIRL) {
				pacGirlY = i;
				pacGirlX = j;
				foodToWIN++;
				map[pacGirlY][pacGirlX] = FOOD;
			} else if (map[i][j] == CHERRY) {
				cherryY = i;
				cherryX = j;
				map[cherryY][cherryX] = EMPTY;
			}
		}
	}
}

/**
 * Алгоритм призрака гоняющегося за PACMAN
 * return 0 - Конец игры
 *        1 - PACMAN еще жив
 */
int redState() {
	// проверяем, у RED задоно ли направление движения
	if (dxRed != 0 || dyRed != 0) {
		long t1 = current_timestamp();
		if (t1 - redLastUpdateTime > RED_SPEED) {
			redX = redX + dxRed;
			redY = redY + dyRed;
			redLastUpdateTime = t1;

			moveBound(&redX, &redY);

			if (isNotWell(redY, redX)) {
				map[oldYRed][oldXRed] = oldRedVal;
				oldRedVal = map[redY][redX];

				if (redX == 15 && redY >= 7 && redY <= 10) {
					dyRed = -1;
					dxRed = 0;
				} else if (dxRed != 0) {
					if (redFlag && redY != pacmanY) {
						if (isNotWellOrDoor(redY + 1, redX)
								&& isNotWellOrDoor(redY - 1, redX)) {
							if (abs(redY + 1 - pacmanY) < abs(redY - 1 - pacmanY)) {
								dyRed = 1;
							} else {
								dyRed = -1;
							}
						} else if (isNotWellOrDoor(redY + 1, redX)) {
							if (abs(redY + 1 - pacmanY) < abs(redY - pacmanY)) {
								dyRed = 1;
							}
						} else if (isNotWellOrDoor(redY - 1, redX)) {
							if (abs(redY - 1 - pacmanY) < abs(redY - pacmanY)) {
								dyRed = -1;
							}
						}
					} else {
						if (isNotWellOrDoor(redY + 1, redX)) {
							dyRed = rand() % 2;
						}

						if (isNotWellOrDoor(redY - 1, redX)) {
							dyRed = -1 * (rand() % 2);
						}
					}

					if (dyRed != 0) {
						dxRed = 0;
					}

				} else if (dyRed != 0) {
					if (redFlag && redX != pacmanX) {
						if (isNotWellOrDoor(redY, redX + 1)
								&& isNotWellOrDoor(redY, redX - 1)) {
							if (abs(redX + 1 - pacmanX) < abs(redX - 1 - pacmanX)) {
								dxRed = 1;
							} else {
								dxRed = -1;
							}
						} else if (isNotWellOrDoor(redY, redX + 1)) {
							if (abs(redX + 1 - pacmanX) < abs(redX - pacmanX)) {
								dxRed = 1;
							}
						} else if (isNotWellOrDoor(redY - 1, redX)) {
							if (abs(redX - 1 - pacmanX) < abs(redX - pacmanX)) {
								dxRed = -1;
							}

						}
					} else {

						if (isNotWellOrDoor(redY, redX + 1)) {
							dxRed = rand() % 2;
						}

						if (isNotWellOrDoor(redY, redX - 1)) {
							dxRed = -1 * (rand() % 2);
						}

					}

					if (dxRed != 0) {
						dyRed = 0;
					}
				}
			} else {
				if (redX == 15 && redY >= 7 && redY <= 10) {
					dyRed = -1;
					dxRed = 0;
				} else {

					redX = oldXRed;
					redY = oldYRed;

					if (dxRed != 0) {
						dxRed = 0;
						if (isNotWellOrDoor(redY + 1, redX)) {
							dyRed = 1;
						} else if (isNotWellOrDoor(redY - 1, redX)) {
							dyRed = -1;
						}
					} else {
						dyRed = 0;
						if (isNotWellOrDoor(redY, redX + 1)) {
							dxRed = 1;
						} else if (isNotWellOrDoor(redY, redX - 1)) {
							dxRed = -1;
						}
					}
				}

			}

			// сеъеи ли PACMAN привидение (или оно нас)
			if (pacmanLooser()) {
				return 0;
			}
		}
	}

	if (redFlag) {
		map[redY][redX] = RED;
	} else {
		map[redY][redX] = SHADOW;
	}

	return 1;
}

/**
 * Алгоритм обработки движения PACMAN на карте
 * return 0 - Конец игры
 *        1 - PACMAN еще жив
 */
int pacManState() {
	// проверяем, у PACMAN задоно ли направление движения
	if (dx != 0 || dy != 0) {
		long t = current_timestamp();

		// должен ли PACMAN переместиться на новую клетку
		if (t - pacmanLastUpdateTime > PACMAN_SPEED) {
			pacmanX = pacmanX + dx;
			pacmanY = pacmanY + dy;

			// запоминаем время перехода на новую клетку
			pacmanLastUpdateTime = t;

			// корректируем координаты PACMAN если надо (чтоб не вышел с поля)
			moveBound(&pacmanX, &pacmanY);

			// если текущая клетка с едой, увиличиваем счетчик съеденного
			if (map[pacmanY][pacmanX] == FOOD) {
				score++;
				configurePcSpeakerSound();
			} else if (map[pacmanY][pacmanX] == POWER_FOOD) {
				// RED становится съедобным
				redFlag = 0;
				// бежит в обратную сторону
				dxRed = -1 * dxRed;
				dyRed = -1 * dyRed;
				// запоминаем время когда RED стал съедобным
				redTime = current_timestamp();
				// за POWER_FOOD тоже точка
				score++;
				configurePcSpeakerSound();
				// и даем еще бонус
				powerBonus += SCORE_POWER_BONUS;
			} else if (map[pacmanY][pacmanX] == CHERRY) {
				cherryBonus += SCORE_CHERY_BONUS;
				configurePcSpeakerSound();
			}

			if (isNotWellOrDoor(pacmanY, pacmanX)) {
				// если в новой клетке не дверь то в старой делаем пустую клетку
				map[oldY][oldX] = EMPTY;
			} else {
				// если в новой клетке стена WALL или дверь DOOR
				// остаемся на прошлой клетке
				pacmanY = oldY;
				pacmanX = oldX;
				// вектор движения сбрасываем (PACMAN останавливается)
				dx = 0;
				dy = 0;
			}

			// рисуем пакмена в координатах текущей клетки карты
			map[pacmanY][pacmanX] = PACMAN;

			// если съеденны все FOOD и POWER_FOOD - PACMAN выиграл
			if (score >= foodToWIN) {
				return 0;
			}

			// сеъеи ли PACMAN привидение (или оно нас)
			if (pacmanLooser()) {
				return 0;
			}

		}

	}
	return 1;
}

/**
 * Алгоритм обработки движения PACGIRL на карте
 * return 0 - Конец игры
 *        1 - PACMAN еще жив
 */
int pacGirlState() {
	// проверяем, у pacGirl задоно ли направление движения
	if (dxPacGirl != 0 || dyPacGirl != 0) {
		long t1 = current_timestamp();
		if (t1 - pacGirlLastUpdateTime > PACGIRL_SPEED) {
			if (pacGirlLastUpdateTime == startTime
					&& map[pacGirlY][pacGirlX] == FOOD) {
				score++;
			}

			pacGirlX = pacGirlX + dxPacGirl;
			pacGirlY = pacGirlY + dyPacGirl;
			pacGirlLastUpdateTime = t1;

			moveBound(&pacGirlX, &pacGirlY);

			// если текущая клетка с едой, увиличиваем счетчик съеденного
			if (map[pacGirlY][pacGirlX] == FOOD) {
				score++;
				configurePcSpeakerSound();
			} else if (map[pacGirlY][pacGirlX] == POWER_FOOD) {
				// RED становится съедобным
				redFlag = 0;
				// бежит в обратную сторону
				dxRed = -1 * dxRed;
				dyRed = -1 * dyRed;
				// запоминаем время когда RED стал съедобным
				redTime = current_timestamp();
				// за POWER_FOOD тоже точка
				score++;
				configurePcSpeakerSound();
				// и даем еще бонус
				powerBonus += SCORE_POWER_BONUS;
			} else if (map[pacGirlY][pacGirlX] == CHERRY) {
				cherryBonus += SCORE_CHERY_BONUS;
				configurePcSpeakerSound();
			}

			if (isNotWellOrDoor(pacGirlY, pacGirlX)) {
				// если в новой клетке не дверь то в старой делаем пустую клетку
				oldPacGirlVal = map[pacGirlY][pacGirlX];
				map[oldPacGirlY][oldPacGirlX] = EMPTY;
			} else {
				// если в новой клетке стена WALL или дверь DOOR
				// остаемся на прошлой клетке
				pacGirlY = oldPacGirlY;
				pacGirlX = oldPacGirlX;
				// вектор движения сбрасываем (PACMAN останавливается)
				dxPacGirl = 0;
				dyPacGirl = 0;
			}

			// рисуем пакмена в координатах текущей клетки карты
			map[pacGirlY][pacGirlX] = PACGIRL;

			// если съеденны все FOOD и POWER_FOOD - PACMAN выиграл
			if (score >= foodToWIN) {
				return 0;
			}

			// сеъеи ли PACMAN привидение (или оно нас)
			if (pacmanLooser()) {
				return 0;
			}
		}
	}

	return 1;
}

/**
 * Обработка нажатых кнопок
 * Pac-Man : стрелочки
 * Pac-Girl:
 * 		a - влево
 * 		s - вниз
 * 		d - вправо
 * 		w - вверх
 */
void playersAction(int ch) {
	switch (ch) {
	// key UP
	case 72: // DOS
		dy = -1;
		dx = 0;
		break;
	case 119:
		dyPacGirl = -1;
		dxPacGirl = 0;
		break;
		// key DOWN
	case 80: // DOS
		dy = 1;
		dx = 0;
		break;
	case 115:
		dyPacGirl = 1;
		dxPacGirl = 0;
		break;
		// key LEFT
	case 75: // DOS
		dx = -1;
		dy = 0;
		break;
	case 97:
		dxPacGirl = -1;
		dyPacGirl = 0;
		break;
		// key RIGHT
	case 77: // DOS
		dx = 1;
		dy = 0;
		break;
	case 100:
		dxPacGirl = 1;
		dyPacGirl = 0;
		break;
	}
}

/**
 * Обновить карту / персонажей, двери, черешню
 * для Серверной, Одиночной, Кооперативной игры
 */
void refreshSingleGame() {
	if (!cherryFlag && redFlag && !cherryBonus
			&& current_timestamp() - startTime > CHERRY_TIME) {
		openDoors();
	}
	// надо ли перерисовать карту
	if (oldX != pacmanX || oldY != pacmanY || oldXRed != redX || oldYRed != redY
			|| oldPacGirlX != pacGirlX || oldPacGirlY != pacGirlY) {
		// если игра сетевая, надо отправить данные о карте
		// 2у игроку, для чего записываем данные в сокет

		refreshMap();
	}
	// надо ли RED перейти в режим погони
	if (redFlag == 0 && (current_timestamp() - redTime > RED_TIME)) {
		redFlag = 1;
		if (dyRed == 0 && dxRed == 0) {
			dyRed = -1;
		}
	}
	// запоминаем текущие координаты PACMAN
	oldX = pacmanX;
	oldY = pacmanY;
	// запоминаем текущие координаты RED
	oldXRed = redX;
	oldYRed = redY;
	// запоминаем текущие координаты PACGIRL
	oldPacGirlX = pacGirlX;
	oldPacGirlY = pacGirlY;
}

/**
 * Проверка наличия файлов с музыкой и шрифтами
 */
char checkFiles() {
	// проверка наличая файла музыки
	if (_access(MUSIC_FILE, R_OK) != 0) {
		printf("%s %s\n", MUSIC_FILE, ERROR_FILE_MESSAGE);
		return 0;
	}

	// проверка наличия файла шрифта
	if (_access(FONT_FILE, R_OK) != 0) {
		printf("%s %s\n", FONT_FILE, ERROR_FILE_MESSAGE);
		return 0;
	}

	return 1;
}

/**
 * SEGA TERA DRIVE SEGA TERA DRIVE SEGA TERA DRIVE
 * Тут идут функции только для SEGA TERA DRIVE
 */


/**
 * SEGA TERA DRIVE
 *
 * Инициализация Mega Drive части Tera Drive
 */
int initTeraDrive() {
	setbuf(stdout, NULL);

	// проверка наличия файла музыки и шрифтв
    if(!checkFiles()) {
        printf("Files are missing. Sadge.\n");
        return 0;
    }

    // без этой фразы CPU Motarolla будет остановлен
    printf("The magic words are %s\n", MAGICWORDS);

    // TODO это вроде больше не надо
	srand(time(NULL));

	// загрузка музыкм из фала
    if(!VGM_load(MUSIC_FILE)) {
        return 0;
    }

    // загрузка шрифта из фала
    if(!MD_loadfont()) {
        return 0;
    }

    // запускаем то что отвечает за чипы SEGA
    if(!MD_setup()) {
        return 0;
    } else {
    	MD_print(1, 10, "Super TeraDrive Pac-Man v1.0 for DOS", 36);
    	MD_print(7, 11, "Exclusive to PROSHIVKA", 22);
    	MD_print(11, 12, "BlodTor 2026", 12);
    }

	return 1;
}

/**
 *  SEGA TERA DRIVE
 *
 *  Нарисовать бонусы, очки
 *  через SEGA VDP на втором мониторе
 */
void segaDrawText() {

	memset(text, 0, 4);
	// количество съеденых черешень
	itoa(cherryBonus, text);
	MD_print(25, 15, text, 4);

	memset(text, 0, 4);
	// количество съеденных призраков
	itoa(redBonus, text);
	MD_print(25, 16, text, 4);

	memset(text, 0, 4);
	// количество съеденных поверапов
	itoa(powerBonus, text);
	MD_print(25, 17, text, 4);

	memset(text, 0, 4);
	// количество съеденных серых точек (еды)
	itoa(score, text);
	MD_print(25, 19, text, 4);

	memset(text, 0, 4);
	// итоговые очки
	itoa(score + redBonus + powerBonus + cherryBonus, text);
	MD_print(22, 24, text, 4);

}

/**
 * Рисую текст бонусов и очков
 */
void drawGameLables() {
	MD_print(12, 15, "Chery bonus:", 12);
	MD_print(12, 16, "Enemy bonus:", 12);
	MD_print(12, 17, "Power bonus:", 12);
	MD_print(14, 19, "Eat bonus:", 10);
	MD_print(15, 24, "SCORE:", 6);
}

/**
 * SEGA TERA DRIVE
 *
 * проигрование музыки на чипах SEGA части, ZILOG Z80 + YAMAHA YM2612
 * чтение нажатых кнопок на контролерах SEGA части
 */
void segaAction() {
    if (isTeraDrive) {

    	// Подкачка VGM-данных из sonic.vgm в кольцевой буфер Z80
    	VGM_feed();

		int ch = 0;

		int controllerState = 0;

		// смотрим что было нажато на контроллере 1
		controllerState = MD_readController(CONTROLLER1_DATA);

		// перевод нажатого на 1 контролере в то что нажимают на клавиатуре
		switch(controllerState) {
			case 0x01: // up
				ch = 72;
				break;
			case 0x02: // down
				ch = 80;
				break;
			case 0x04: // left
				ch = 75;
				break;
			case 0x08:  // right
				ch = 77;
				break;
			case 0x40: // A
				//MD_setVDP();
				break;
			case 0x10: // B
				//MD_setVGA();
				break;
			case 0x20: // C
				// ничего не делаем
				break;
			case 0x80: // Start
				// ничего не делаем
				break;
		}

		// Обработка нажатых кнопок для 1 контролера
		playersAction(ch);
		ch = 0;

		// смотрим что было нажато на контроллере 2
		controllerState = MD_readController(CONTROLLER2_DATA);

		// перевод нажатого на 2 контролере в то что нажимают на клавиатуре
		switch(controllerState) {
			case 0x01: // up
				ch = 119;
				break;
			case 0x02: // down
				ch = 115;
				break;
			case 0x04: // left
				ch = 97;
				break;
			case 0x08:  // right
				ch = 100;
				break;
			case 0x40: // A
				//MD_setVDP();
				break;
			case 0x10: // B
				//MD_setVGA();
				break;
			case 0x20: // C
				// ничего не делаем
				break;
			case 0x80: // Start
				// ничего не делаем
				break;
		}

		// Обработка нажатых кнопок для 2 контролера
		playersAction(ch);

		// отображаю значение бонусов и очков
		segaDrawText();
    }
}

/**
 * SEGA TERA DRIVE SEGA TERA DRIVE SEGA TERA DRIVE
 * конец функций только для SEGA TERA DRIVE
 */



/**
 *  Основной цикл игры
 *  для одинойной или кооперативной игры на одном компьютере
 *      appType == SINGLE_APPLICATION
 *  или 1 игроком на сервере в сетевом режиме
 *   	appType == SERVER_APPLICATION
 */
int game() {
	// нажатая клавиша на клавиатуре
	int ch;
	do {
		// вертикальная синхронизация VGA PC видеокарты
		waitPcVsyncVGA();

		// проиграть звук поедания если надо
		playPcSpeakerSound();

		// обновить карту / персонажей на экране
		refreshSingleGame();

		// проверяем нажата ли кнопка
		if (kbhit()) {

			// оределяем какая кнопка нажата
			ch = getch(); // Linux getchar() ;
			if (ch == 0)
				ch = getch(); // only DOS


			// Обработка нажатых кнопок
			// в оденочной игре или в кооперативной с одного компьютера
			// и на Сервере 1 игроком при сетевой игре
			// в этом режиме можно управлять обоими персонажами
			playersAction(ch);
		}

		// действия необходимые сделать на стороне чипов от SEGA
		segaAction();

		// Pac-Man
		if (!pacManState()) {
			return 0;
		}

		// RED 
		if (!redState()) {
			return 0;
		}

		// Pac-Girl
		if (!pacGirlState()) {
			return 0;
		}


		// Выход из игры 'q'
	} while (ch != 'q');

	return 1;
}


/**
 * Точка входа в программу
 */
int main(int argc, char *argv[]) {
	printf("\nSuper TeraDrive Pac-Man v1.0 for DOS (SEGA TeraDrive Intel 80286)\n\n\n");

	if (initTeraDrive()) {
		isTeraDrive = 1;
		printf("\n!!! Run SEGA TeraDrive version !!! \n");
	} else {
		isTeraDrive = 0;
		printf("\n!!! Run NOT SEGA TeraDrive version !!! \n");
	}

	// Начальные настройки по карте
	init();

	// запомнить видеорежим
	videoMode();

	// нарисовать карту и персонажей на экране
	showMap();

	if (isTeraDrive) {
		// включаем музыку
		VGM_start();
		drawGameLables();
	}

    // запуск игры
	game();

	// отключаем спикер
	offPcSpeakerSound();

	// обновить последний раз карту и персонажей на экране
	refreshMap();

	if (isTeraDrive) {
		// выводим итоговый результат игры
		segaDrawText();
		// выключаем музыку
		VGM_stop();
		// освобождаем память выделенную под музыку
		VGM_free();
		MD_shutdown();
	}

	// вернуть видеорежим и выгрузить картинки из памяти для DOS
	setBackStartVideoMode(old_apage, old_vpage);


	// набранные очки 
	printf("\nScore %d\n", score + redBonus + powerBonus + cherryBonus);

	// если съеденны все FOOD и POWER_FOOD - PACMAN выиграл
	if (score >= foodToWIN) {
		printf("\n YOU WINNER :)!\n");
	} else {
		printf("\n YOU LOOSER :(\n");
	}

	printf(" GAME OVER!\n \nDeveloper: BlodTor\nDisigners: Eva & Lisa\n\n\t2026\n");
	return 0;
}
