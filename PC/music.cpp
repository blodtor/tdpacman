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
#include "music.h"
#include "md.h"

// массив с загруженным музыуальным файлом vgm
unsigned char far *musicData = NULL;

// смещение (offset) начала аудиоданных в файле формата VGM (Video Game Music до версии 1.50)
unsigned long startPos = 0x40;

// позиция (offset) в файле, на которую плеер должен перемотать трек при достижении конца, чтобы зациклить мелодию
unsigned long loopPos = 0x40;

// указатель чтения (курсор), который отслеживает, какой именно байт файла воспроизводится прямо сейчас.
unsigned long currentPlaybackPos = 0x40;

// размер файла
long fileSize = 0;

// Переменные для банка PCM-сэмплов (DAC YM2612)

// адрес (смещения) начала блока оцифрованного звука (PCM-сэмплов) внутри VGM-файла — например, голосов, криков
// («SE-GA!»), взрывов или ударных, которые воспроизводятся через 6-й канал чипа YM2612 в режиме ЦАП (DAC).
unsigned long pcmBankStart = 0;

// общий размер блока PCM-сэмплов в байтах, который находится внутри VGM-файла.
unsigned long pcmBankSize = 0;

//  текущий курсор (смещение) внутри блока оцифрованных звуков,
unsigned long pcmOffset = 0;

/**
 * Считывает 32-битное беззнаковое целое число в формате Little-Endian
 * из массива байтов buf по заданному смещению offset.
 *
 * Формат VGM хранит все многобайтовые числа (размеры блоков, смещения петель,
 * длительности пауз) в порядке Little-Endian (младший байт идет первым по меньшему адресу).
 * На платформах с порядком байтов Big-Endian (например, Motorola 68000 в Sega Mega Drive)
 * или при невыровненном доступе к памяти нельзя просто привести указатель к (unsigned long *) —
 * число прочитается задом наперед или вызовет аппаратное исключение (Address Error).
 *
 * buf - vgm данные в виде массива
 * offset - смещение из которого нужно достать данные
 */
unsigned long readLE32(unsigned char far *buf, unsigned int offset) {
	return ((unsigned long) buf[offset])
			| ((unsigned long) buf[offset + 1] << 8)
			| ((unsigned long) buf[offset + 2] << 16)
			| ((unsigned long) buf[offset + 3] << 24);
}

/**
 * Загружаем Z80-плеер в RAM Mega Drive и запускаем
 *
 * z80Binary - массив команд для Z80 который будет проигровать музыку в машинных кодах
 * binSize - размер массива с машинным кодом
 */
void Z80_initPlayer(const unsigned char *z80Binary, unsigned int binSize) {
	unsigned int i;

	MD_saveWindow();

	// Снимаем сброс (байт 0x01 в 0xA11200) и запрашиваем шину Z80
	MD_updateWindow(Z80_RESET);
	MD_memoryWriteB(Z80_RESET, 0x01);
	Z80_requestBus();

	// Копируем бинарник Z80-плеера в Z80 RAM (0xA00000)
	MD_updateWindow(Z80_RAM_ADDR);
	for (i = 0; i < binSize; i++) {
		MD_memoryWriteB(Z80_RAM_ADDR + i, z80Binary[i]);
	}

	// Сбрасываем указатели кольцевого буфера
	MD_memoryWriteB(Z80_RAM_ADDR + Z80_READ_PTR, 0);
	MD_memoryWriteB(Z80_RAM_ADDR + Z80_READ_PTR + 1, 0);
	MD_memoryWriteB(Z80_RAM_ADDR + Z80_WRITE_PTR, 0);
	MD_memoryWriteB(Z80_RAM_ADDR + Z80_WRITE_PTR + 1, 0);

	// Делаем импульс RESET (0x00 -> 0x01) и отпускаем шину
	MD_updateWindow(Z80_RESET);
	MD_memoryWriteB(Z80_RESET, 0x00);
	delay(5);
	Z80_releaseBus();
	delay(2);
	MD_memoryWriteB(Z80_RESET, 0x01);

	MD_restoreWindow();
}

/* Подкачка VGM-данных в кольцевой буфер Z80
 *
 * vgmData - массив из которого загружаем музыку из VGM
 * playPos - какой именно байт в vgmData воспроизводится прямо сейчас
 * loopPos - позиция в vgmData, на которую плеер должен перемотать трек при достижении конца, чтобы зациклить мелодию
 * fileSize - размер файла данных - vgmData
 */
void Z80_feedBuffer(unsigned char far *vgmData, unsigned long *playPos, unsigned long loopPos, unsigned long fileSize) {
	unsigned int readPtr, writePtr, freeSpace;

	MD_saveWindow();
	Z80_requestBus();

	MD_updateWindow(Z80_RAM_ADDR);
	readPtr = MD_memoryReadB(Z80_RAM_ADDR + Z80_READ_PTR)
			| (MD_memoryReadB(Z80_RAM_ADDR + Z80_READ_PTR + 1) << 8);
	writePtr = MD_memoryReadB(Z80_RAM_ADDR + Z80_WRITE_PTR)
			| (MD_memoryReadB(Z80_RAM_ADDR + Z80_WRITE_PTR + 1) << 8);

	if (writePtr >= readPtr) {
		freeSpace = (Z80_RING_SIZE - 1) - (writePtr - readPtr);
	} else {
		freeSpace = (readPtr - writePtr) - 1;
	}

	// Заливаем порциями не более 1024 байт за раз, чтобы не тормозить кадр игры
	if (freeSpace > 1024) {
		freeSpace = 1024;
	}

	while (freeSpace > 16) {
		unsigned char cmd = vgmData[*playPos];

		if (cmd == 0x66) {
			*playPos = loopPos;
			continue;
		} else if (cmd == 0x67) {
			// Обязательно перепрыгиваем блок данных (PCM-банк)
			unsigned char blockType = vgmData[*playPos + 2];
			unsigned long blockSize = readLE32(vgmData,
					(unsigned int) (*playPos + 3));
			if (blockType == 0x00) {
				pcmBankStart = *playPos + 7;
				pcmBankSize = blockSize;
				pcmOffset = 0;
			}
			*playPos += (7 + blockSize);
		} else if (cmd == 0xE0) {
			pcmOffset = readLE32(vgmData, (unsigned int) (*playPos + 1));
			*playPos += 5;
		} else if (cmd >= 0x80 && cmd <= 0x8F) {
			// Передаем PCM-сэмпл как команду 0x52 (YM2612 reg 0x2A) + паузу 0x7n
			unsigned char wait = cmd & 0x0F;
			if (pcmBankSize > 0 && pcmOffset < pcmBankSize) {
				MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, 0x52);
				writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
				MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, 0x2A);
				writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
				MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr,
						vgmData[pcmBankStart + pcmOffset]);
				writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
				pcmOffset++;
				freeSpace -= 3;
			}
			if (wait > 0) {
				MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr,
						0x70 | (wait - 1));
				writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
				freeSpace -= 1;
			}
			*playPos += 1;
		} else if (cmd == 0x50) {
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, cmd);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr,
					vgmData[*playPos + 1]);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			*playPos += 2;
			freeSpace -= 2;
		} else if (cmd == 0x52 || cmd == 0x53 || cmd == 0x61) {
			unsigned char b1 = vgmData[*playPos + 1];
			unsigned char b2 = vgmData[*playPos + 2];
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, cmd);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, b1);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, b2);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			*playPos += 3;
			freeSpace -= 3;
		} else if (cmd == 0x62 || cmd == 0x63 || (cmd >= 0x70 && cmd <= 0x7F)) {
			MD_memoryWriteB(Z80_RAM_ADDR + Z80_RING_BASE + writePtr, cmd);
			writePtr = (writePtr + 1) & (Z80_RING_SIZE - 1);
			*playPos += 1;
			freeSpace -= 1;
		} else if ((cmd >= 0x30 && cmd <= 0x3F) || cmd == 0x4F || cmd == 0x94) {
			*playPos += 2;
		} else if ((cmd >= 0x40 && cmd <= 0x4E) || (cmd >= 0x51 && cmd <= 0x5F)
				|| (cmd >= 0xA0 && cmd <= 0xBF)) {
			*playPos += 3;
		} else if (cmd >= 0xC0 && cmd <= 0xDF) {
			*playPos += 4;
		} else if (cmd == 0x90 || cmd == 0x91 || cmd == 0x95 || cmd >= 0xE1) {
			*playPos += 5;
		} else if (cmd == 0x92) {
			*playPos += 6;
		} else if (cmd == 0x93) {
			*playPos += 11;
		} else if (cmd == 0x68) {
			*playPos += 12;
		} else {
			(*playPos)++;
		}

		if (*playPos >= fileSize) {
			*playPos = loopPos;
		}
	}

	MD_memoryWriteB(Z80_RAM_ADDR + Z80_WRITE_PTR, writePtr & 0xFF);
	MD_memoryWriteB(Z80_RAM_ADDR + Z80_WRITE_PTR + 1, (writePtr >> 8) & 0xFF);

	Z80_releaseBus();
	MD_restoreWindow();
}

/**
 * Подкачка VGM данных из оперативки (массив musicData) в кольцевой буфер Z80
 */
void VGM_feed() {
	Z80_feedBuffer(musicData, &currentPlaybackPos, loopPos, fileSize);
}

/**
 * отправляет одну команду в звуковой синтезатор Yamaha YM2612,
 * но делает это не с самой приставки Mega Drive, а с ПК под управлением MS-DOS через внешний аппаратный адаптер
 * например, ISA-плату с распаянными чипами Mega Drive
 *
 *  addrPort - адрес номера регистра для группы каналов
 *  dataPort - адрес порта для записи значения в выбранный регистр каналов
 *  reg - регистр это однобайтовый номер (адрес) внутренней ячейки памяти звукового чипа Yamaha YM2612
 *  val - команда для Yamaha YM2612
 */
void YM2612_write(unsigned long addrPort, unsigned long dataPort, unsigned char reg, unsigned char val) {
	MD_memoryWriteB(addrPort, reg);
	inp(0x80);
	MD_memoryWriteB(dataPort, val);
	inp(0x80);
	inp(0x80);
}

/**
 * выключаем звук на YM2612
 */
void YM2612_mute(void) {
	unsigned char ch, reg;

	// Принудительно сбрасываем кэш окна, чтобы MD_updateWindow гарантированно записал в порты 0x1166/0x1167
	outp(0x1167, 0x0A);
	outp(0x1166, 0x11);
	MD_memoryWriteB(Z80_BUSREQ, 0x01);

	// Открываем окно на YM2612 (0xA04000 -> upper=0x0A, lower=0x04) напрямую
	outp(0x1167, 0x0A);
	outp(0x1166, 0x04);

	// Key Off для всех 6 каналов с задержкой
	for (ch = 0; ch < 3; ch++) {
		YM2612_write(YM_ADDR_0, YM_DATA_0, 0x28, ch);
		YM2612_write(YM_ADDR_0, YM_DATA_0, 0x28, ch + 4);
	}

	// Убираем громкость всех операторов в 0 (TL = 0x7F)
	for (reg = 0x40; reg <= 0x4F; reg++) {
		YM2612_write(YM_ADDR_0, YM_DATA_0, reg, 0x7F);
		YM2612_write(YM_ADDR_1, YM_DATA_1, reg, 0x7F);
	}

	// Выключаем DAC
	YM2612_write(YM_ADDR_0, YM_DATA_0, 0x2B, 0x00);

	// Отпускаем Z80 и восстанавливаем кэш окна
	outp(0x1167, 0x0A);
	outp(0x1166, 0x11);
	MD_memoryWriteB(Z80_BUSREQ, 0x00);
}

/**
 * Загрузка vgm файла с музыкой - sonic.vgm в память
 * а так же начальный анализ файла - версии vgm, начало музыки в файле, где петля
 * и т.д.
 */
unsigned char VGM_load(const char *fileName) {
	unsigned int i;
	FILE *musicFb;
	int musicByte;
	unsigned long vgmVersion;
	unsigned long rawLoopOffset;
	unsigned long rawDataOffset;

	musicFb = fopen(fileName, "rb");
	if (musicFb == NULL) {
		printf("Couldn't open %s.\n", fileName);
		return 0;
	}

	fseek(musicFb, 0L, SEEK_END);
	fileSize = ftell(musicFb);
	rewind(musicFb);

	if (fileSize < 0x40 || fileSize > 65535L) {
		printf("Invalid file size (%ld bytes).\n", fileSize);
		fclose(musicFb);
		return 0;
	}

	printf("Loading music %s (%ld bytes) ", fileName, fileSize);
	musicData = (unsigned char far*) _fmalloc((size_t) fileSize);
	if (musicData == NULL) {
		printf("Couldn't allocate memory.\n");
		fclose(musicFb);
		return 0;
	}

	for (i = 0; i < (unsigned int) fileSize; i++) {
		musicByte = fgetc(musicFb);
		if (musicByte == EOF)
			break;
		musicData[i] = (unsigned char) musicByte;
		if (i % 100 == 0)
			printf(".");
	}
	printf("\n");
	fclose(musicFb);

	if (musicData[0] != 'V' || musicData[1] != 'g' || musicData[2] != 'm'
			|| musicData[3] != ' ') {
		printf("Error: Not a valid uncompressed VGM file.\n");
		VGM_free();
		return 0;
	}

	vgmVersion = readLE32(musicData, 0x08);
	if (vgmVersion >= 0x00000150UL) {
		rawDataOffset = readLE32(musicData, 0x34);
		startPos = (rawDataOffset > 0) ? (0x34 + rawDataOffset) : 0x40;
	} else {
		startPos = 0x40;
	}

	rawLoopOffset = readLE32(musicData, 0x1C);
	loopPos = (rawLoopOffset > 0) ? (0x1C + rawLoopOffset) : startPos;

	if (startPos >= (unsigned long) fileSize
			|| loopPos >= (unsigned long) fileSize) {
		printf("Error: Corrupted VGM header offsets.\n");
		VGM_free();
		return 0;
	}

	currentPlaybackPos = startPos;
	pcmBankStart = 0;
	pcmBankSize = 0;
	pcmOffset = 0;

	printf("VGM v%lX.%02lX | Start: 0x%lX | Loop: 0x%lX\n", vgmVersion >> 8,
			vgmVersion & 0xFF, startPos, loopPos);

	return 1;
}

/**
 * освобождение памяти выделенной для vgm музыки
 */
void VGM_free() {
	if (musicData != NULL) {
		_ffree(musicData);
		musicData = NULL;
	}
}

/**
 * Запускаем проигрование vgm
 */
void VGM_start() {
	// Загружаем Z80-плеер в RAM Mega Drive и запускаем
	Z80_initPlayer(z80Binary, sizeof(z80Binary));

	// Первичная полная заливка буфера c vepsrjq перед стартом
	for (int i = 0; i < 4; i++) {
		VGM_feed();
	}
}

/**
 * остановить проигрование музыки
 */
void VGM_stop() {
	// Остановка при выходе: удерживаем Z80 в сбросе и глушим чипы
	MD_saveWindow();
	MD_updateWindow(Z80_RESET);
	MD_memoryWriteB(Z80_RESET, 0x00);
	MD_restoreWindow();

	MD_updateWindow(PSG_ADDR);
	MD_memoryWriteB(PSG_ADDR, 0x9F);
	MD_memoryWriteB(PSG_ADDR, 0xBF);
	MD_memoryWriteB(PSG_ADDR, 0xDF);
	MD_memoryWriteB(PSG_ADDR, 0xFF);
	YM2612_mute();
}
