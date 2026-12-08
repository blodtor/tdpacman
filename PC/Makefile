# Для сборки из под Linux консольной версии игры для GNU/Linux и версии под DOS  для SEGA Tera Drive Intel 80286
#
# чтоб собрать версию для DOS нужен openwatcom 1.9 https://openwatcom.org/ftp/install/
# надо добавить в PATH путь до openwatcom/binl
#
# > export WATCOM=/opt/openwatcom
# > export PATH=$PATH:$WATCOM/binl
#
# предполагается что openwatcom 1.9 для Linux установлен в opt/openwatcom
#
# чтоб собрать все надо запустить: 
# > make
#
# чтоб собрать для DOS 
# > make tpacman.exe
#
# запустить после сборки версию для DOS из Linux можно так: 
# > dosbox-x -conf tera-drive-linux.conf
# > tpacman.exe
#
# собрать под linux для debug 
#	CFLAGS += -g
# собрать под linux для run (бинарник только с оптимизацией)
CFLAGS += -O2

# собрать под linux с linuxtools, надо раскоментировать флаги ниже 
#	CFLAGS += -g -pg -fprofile-arcs -ftest-coverage
#	LDFLAGS += -pg -fprofile-arcs -ftest-coverage
#	EXTRA_CLEAN += pacman.gcda pacman.gcno $(PROJECT_ROOT)gmon.out
#	EXTRA_CMDS = rm -rf pacman.gcda

# заголовочные файлы библиотек openwatcom необходимые для сборки под DOS
openwatcom_h_dir = /opt/openwatcom/h

# модель памяти при сборке под DOS
memory_model = -mc

# опции компиляции под DOS
compile_options = -0 $(memory_model) -oh -os -s -zp2 -zpw -we

# опции компиляции под DOS - пути к исходникам и заголовочным файлам
compile_options += -i=$(openwatcom_h_dir)

# собираем из под Linux исполняемые файлы для DOS с удалением файлов прошлой сборки
all: clean tpacman.exe

# сборка для DOS - SEGA Tera Drive
tpacman.exe: tpacman.o md.o music.o
	wlink system dos option map option eliminate option stack=4096 name $@ file tpacman.o, md.o, music.o

tpacman.o: tpacman.cpp 
	wpp tpacman.cpp $(compile_options)
	
md.o: md.cpp 
	wpp md.cpp $(compile_options)
	
music.o: music.cpp
	wpp music.cpp $(compile_options)
	
# удалить все фалы сборки
clean:
	rm -fr tpacman.exe *.o *.obj *.map $(EXTRA_CLEAN)
