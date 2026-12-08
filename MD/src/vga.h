/**
 * библиотека взята тут
 * https://github.com/RetroSwim/TeradriveCode/tree/main/MD/src
 *
 * от retroswim
 */

#ifndef _VGA_H_
#define _VGA_H_

void VGA_mode(u8 mode, u8 switchPosRGB);
void VGA_fontBackup();
void VGA_fontRestore();
void VGA_paletteBackup();
void VGA_paletteRestore();

#endif // _VGA_H_
