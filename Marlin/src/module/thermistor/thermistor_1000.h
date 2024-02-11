/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2020 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * Based on Sprinter and grbl.
 * Copyright (c) 2011 Camiel Gubbels / Erik van der Zalm
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * 
 * 
 * Custom for original TWOTREES SAPPHIRE PLUS
 */
#pragma once

// R25 = 100 kOhm, beta25 = 4092 K, 4.7 kOhm pull-up, bed thermistor
constexpr temp_entry_t temptable_1[] PROGMEM = {
  { OV(  18), 328 },
  { OV(  19), 323 },
  { OV(  20), 318 },
  { OV(  22), 313 },
  { OV(  23), 308 },
  { OV(  25), 303 },
  { OV(  27), 298 },
  { OV(  28), 293 },
  { OV(  31), 288 },
  { OV(  33), 283 },
  { OV(  35), 278 },
  { OV(  38), 273 },
  { OV(  41), 268 },
  { OV(  44), 263 },
  { OV(  48), 258 },
  { OV(  52), 253 },
  { OV(  56), 248 },
  { OV(  61), 243 },
  { OV(  66), 238 },
  { OV(  71), 233 },
  { OV(  78), 228 },
  { OV(  84), 223 },
  { OV(  92), 218 },
  { OV( 100), 213 },
  { OV( 109), 208 },
  { OV( 120), 203 },
  { OV( 131), 198 },
  { OV( 143), 193 },
  { OV( 156), 188 },
  { OV( 171), 183 },
  { OV( 187), 178 },
  { OV( 205), 173 },
  { OV( 224), 168 },
  { OV( 245), 163 },
  { OV( 268), 158 },
  { OV( 293), 153 },
  { OV( 320), 148 },
  { OV( 348), 143 },
  { OV( 379), 138 },
  { OV( 411), 133 },
  { OV( 445), 128 },
  { OV( 480), 123 },
  { OV( 516), 118 },
  { OV( 553), 113 },
  { OV( 591), 108 },
  { OV( 628), 103 },
  { OV( 665),  98 },
  { OV( 702),  93 },
  { OV( 737),  88 },
  { OV( 770),  83 },
  { OV( 801),  78 },
  { OV( 830),  73 },
  { OV( 857),  68 },
  { OV( 881),  63 },
  { OV( 903),  58 },
  { OV( 922),  53 },
  { OV( 939),  48 },
  { OV( 954),  43 },
  { OV( 966),  38 },
  { OV( 977),  33 },
  { OV( 985),  28 },
  { OV( 993),  23 },
  { OV( 999),  18 },
  { OV(1004),  13 },
  { OV(1008),  8 },
  { OV(1012),  3 },
  { OV(1016), -2 },
  { OV(1020), -7 }
};
