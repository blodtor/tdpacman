TeraDrive Pac-Man v1.0
Pac-Man для Sega TeraDrive (Motorola 68000, Zilog Z80, Intel 80286)

Игра для двух игроков, включая возможность игры по сети на двух устройствах
через SEGA Link Cable (Zero Tolerance Link Cable), подключаемый во второй порт.
Можно играть на клавиатуре или контроллерах для SEGA Mega Drive, воткнутых в соответствующие порты SEGA TeraDrive.
Управление с клавиатуры: стрелочки - игра за Pac-Man (1-й игрок) и WASD - игра за Pac-Girl (2-й игрок).
Enter и пробел - пауза (дублируют кнопку Start на контроллере).

Игра будет отрисовываться на двух мониторах одновременно, подключённых к разъёму D-SUB и к композитному выходу Audio/Video; 
в обоих случаях изображение рисует VDP SEGA 315-5313.

Но можно изменить режим вывода изображения для монитора, подключённого к разъёму D-SUB: 
Если нажать кнопку «B» на первом контроллере, то картинка начнёт рисоваться с помощью 
VGA от Western Digital, распаянного на мат. плате. Режим будет текстовым - 80 символов на строку.
На экран будет выводиться информация о бонусах и очках.

Если нажать кнопку «C» на первом контроллере, то картинка начнёт рисоваться с помощью 
VGA от Western Digital. Режим будет текстовым - 40 символов на строку.
На экран будет выводиться информация о бонусах и очках.

Если нажать кнопку «A» на первом контроллере, то картинку начнёт рисовать VDP SEGA 315-5313.
На экран будет выводиться сама игра - то же самое, что выводится на композитный выход Audio/Video 
другого монитора. 

Звуковые эффекты и музыка проигрываются с помощью Zilog Z80 и YAMAHA 3438 (YAMAHA 2612), 
распаянных на материнской плате SEGA TeraDrive.

Посмотреть, что такое SEGA Link Cable на примере Zero Tolerance и Super Turbo MEGA Pac-Man, можно тут:
https://youtu.be/aLk8tDrjZ50

Я использовал SGDK версию 2.12 - свободный и открытый development kit для Sega Mega Drive / Sega Genesis
https://github.com/Stephane-D/SGDK.git

И SGDK_wine - Wine wrapper скрипт, генерирующий /opt/SGDK/makefile_wine.gen
для SGDK, чтобы использовать его в Linux
https://github.com/Franticware/SGDK_wine.git

Для реализации активно использовались наработки от RetroSwim:
https://github.com/RetroSwim/TeradriveCode/tree/main/MD

Реализация этой версии основана на Super Turbo MEGA Pac-Man v2.12 
https://github.com/blodtor/spacman/tree/sgdk_2.12


Описание игры:
1-й игрок управляет Pac-Man, за которым гоняется красный призрак.
Если призрак догонит Pac-Man — игра заканчивается.
Если Pac-Man или Pac-Girl съедят зеленую точку, призрак станет фиолетовым и начнет убегать, так как теперь его можно съесть.
2-й игрок управляет Pac-Girl. Она помогает собирать точки на уровне. При этом ни Pac-Man, ни призрак не могут съесть 
Pac-Girl (она бессмертна), и она не может съесть их.
Игра завершается победой, если игроки соберут всю еду (белые и зеленые точки) на уровне.
В доме призраков через некоторое время появляется вишня — за ее поедание просто начисляются очки; чтобы выиграть, есть ее не обязательно!
В меню выбора количества игроков можно выбрать, кто каким персонажем будет управлять. Для этого в меню '2 PLAYERS' нажмите вправо, 
чтобы первый игрок управлял Pac-Girl, а второй — Pac-Man, или влево, чтобы вернуть настройки по умолчанию.


Изменения:
- поддержка вывода на 2 монитора в том числе через VGA IBM PC в текстовом режиме 
- обработка нажатых клавиш на клавиатуре IBM PC воткнутой в PS/2 порт


Бинарники:
spacman-rus/tspacman[RUS].bin - русская версия игры с комментариями к коду на русском языке

Библиотека с реализацией SEGA Link Cable Protocol (LCP) - протокол для обмена данными через SEGA Link Cable:
link_cable.h - заголовочный файл библиотеки Link Cable Protocol (LCP)
               протокол для обмена данными через SEGA Link Cable двух приставок
               Sega Mega Drive / Sega Genesis,
               который подключается во второй порт приставок (из английской версии удален!)
link_cable.c - реализация протокола для обмена данными через SEGA Link Cable
               двух приставок Sega Mega Drive / Sega Genesis (из английской версии удален!)
               
Библиотека для опроса клавиатуры PC на SEGA TeraDrive с картриджа SEGA MD
pc_kbd.h - заголовочный файл библиотеки
pc_kbd.с - реализация библиотеки

Библиотека для работы с PC частью SEGA TeraDrive с картриджа SEGA MD
teradrive.h - заголовочный файл библиотеки
teradrive.c - реализация библиотеки
за основу взяты:
https://github.com/RetroSwim/TeradriveCode/blob/main/MD/src/teradrive.h
https://github.com/RetroSwim/TeradriveCode/blob/main/MD/src/teradrive.c

vga.h - заголовочный файл библиотеки
vga.c - реализация библиотеки
за основу взяты:
https://github.com/RetroSwim/TeradriveCode/blob/main/MD/src/vga.h
https://github.com/RetroSwim/TeradriveCode/blob/main/MD/src/vga.c

Остальные файлы относительно каталогов spacman-eng или spacman-rus

src - исходные коды
res - ресурсные файлы
out - результаты сборки

Файлы для сборки из консоли:
compile.sh - сборка под Linux! Запускает сборку через wine, использует SGDK
             у меня лежит тут /opt/SGDK
             нужно сгенерировать /opt/SGDK/makefile_wine.gen, чтобы собралось
             также нужна Java (у меня работало с OpenJDK 17)

Сборка под Linux:
> ./compile.sh

Собранный ROM игры будет тут:
[папка с проектом]/out/rom.bin

Как настроить среду разработки Eclipse и собрать проект из исходного кода
в Linux можно посмотреть тут:
https://youtu.be/-aXpth57_bk

в MacOS тут:
https://youtu.be/Y1cP78FogVw

в Windows тут:
https://youtu.be/pKn18b16gmI

Ресурсные файлы:
res/bg/sega.png - задний фон с логотипом SEGA (заставка)
res/bg/menu.png - задний фон с меню (выбор количества игроков и распределение персонажей)
res/bg/map.png  - задний фон с картой (стены, еда, усиления)

res/sound/cherry.wav - звук поедания вишни
res/sound/comicszone.vgm - музыка во время игры из Comix Zone
res/sound/connect.wav - звук при соединении приставок через Link Cable
res/sound/contrah.vgm - музыка во время выбора количества игроков из Contra - Hard Corps
res/sound/disconnect.wav - звук при отключении приставки от другой
res/sound/eat.wav - звук поедания точки
res/sound/eatred.wav - звук поедания призрака
res/sound/fatality.vgm - музыка при GAME OVER из Mortal Kombat 3
res/sound/powerup.wav - звук при поедании усиления
res/sound/sega.wav - звук SEGA на заставке
res/sound/shadow.wav - звук, когда призрак съедобен
res/sound/sonic.vgm - музыка на заставке из Sonic
res/sound/victory.vgm - музыка при победе из Contra - Hard Corps

res/sprite/cherry.png - спрайт черешни
res/sprite/door.png - спрайт двери
res/sprite/pacgirl.png - спрайты Pac-Girl
res/sprite/pacman.png - спрайты Pac-Man
res/sprite/pause.png - спрайт PAUSE
res/sprite/red.png - спрайт призрака RED
res/sprite/sonic.png - спрайты Соника для заставки

res/font.png - шрифты для русского языка

res/resources.res - описание импортируемых ресурсов

Исходный код:
src/main.c - код игры
src/main.h - заголовочный файл игры с глобальными переменными,
             константами, объявлением функций приложения
                
res/resources.h - заголовочный файл, описывающий импортируемые ресурсы (генерируется при сборке из res/resources.res)

BlodTor 03.12.2026
