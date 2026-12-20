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
 */

#include "../../../inc/MarlinConfig.h"

#if ENABLED(GCODE_MACROS)

#include "../../gcode.h"
#include "../../queue.h"
#include "../../parser.h"
#include "../../../MarlinCore.h"

char gcode_macros[GCODE_MACROS_SLOTS][GCODE_MACROS_SLOT_SIZE + 1] = {{ 0 }};

#if ENABLED(HOVEN_PROGRAMS)
  // Hoven: built-in oven programs for empty slots M810-M813. They run inside Marlin,
  // so they always finish (and switch the heater off) even without a host.
  // M108 (emergency parser) aborts: heater off, timer stopped.
  bool hoven_abort = false;

  // "M0 S<sec> <msg>" lines of a program are timed waits that no "Continue"
  // (host prompt or LCD click) can skip: only M108 (hoven_abort) ends them early.
  static void hoven_wait(const char *args) {
    char *msg;
    const uint32_t sec = strtoul(args, &msg, 10);
    while (*msg == ' ') msg++;
    KEEPALIVE_STATE(IN_PROCESS);
    const millis_t end_ms = millis() + sec * 1000UL;
    millis_t next_ms = millis();
    while (!hoven_abort && PENDING(millis(), end_ms)) {
      if (ELAPSED(millis(), next_ms)) {
        next_ms = millis() + 60000UL;
        const uint32_t left = (end_ms - millis()) / 60000UL + 1;
        char s[MAX_CMD_SIZE];
        sprintf_P(s, PSTR("M117 %luh%02lu %s"), (unsigned long)(left / 60), (unsigned long)(left % 60), msg);
        GcodeSuite::process_subcommands_now(s);
        SERIAL_ECHOLNPGM("Hoven: ", msg, " - restano ", left, " min");
      }
      idle();
    }
  }

  static void hoven_run(FSTR_P const fprog) {
    hoven_abort = false;
    char buf[MAX_CMD_SIZE];
    PGM_P p = FTOP(fprog);
    while (pgm_read_byte(p)) {
      uint8_t i = 0;
      char c;
      while ((c = pgm_read_byte(p)) && c != '\n') { if (i < sizeof(buf) - 1) buf[i++] = c; p++; }
      buf[i] = '\0';
      if (c) p++;
      if (hoven_abort) break;
      if (!strncmp_P(buf, PSTR("M0 S"), 4)) hoven_wait(buf + 4);
      else if (i) GcodeSuite::process_subcommands_now(buf);
    }
    if (hoven_abort) GcodeSuite::process_subcommands_now(F("M140 S0\nM77\nM117 Programma interrotto"));
    hoven_abort = false;
  }
#endif

/**
 * M810_819: Set/execute a G-code macro.
 *
 * Usage:
 *   M810 <command>|...   Set Macro 0 to the given commands, separated by the pipe character
 *   M810                 Execute Macro 0
 */
void GcodeSuite::M810_819() {
  const uint8_t index = parser.codenum - 810;
  if (index >= GCODE_MACROS_SLOTS) return;

  const size_t len = strlen(parser.string_arg);

  if (len) {
    // Set a macro
    if (len > GCODE_MACROS_SLOT_SIZE)
      SERIAL_ERROR_MSG("Macro too long.");
    else {
      char c, *s = parser.string_arg, *d = gcode_macros[index];
      do {
        c = *s++;
        *d++ = c == '|' ? '\n' : c;
      } while (c);
    }
  }
  else {
    // Execute a macro
    char * const cmd = gcode_macros[index];
    if (strlen(cmd)) process_subcommands_now(cmd);
    #if ENABLED(HOVEN_PROGRAMS)
      else switch (index) {
        case 0: hoven_run(F(HOVEN_PROG_PLA));    break;
        case 1: hoven_run(F(HOVEN_PROG_PETG));   break;
        case 2: hoven_run(F(HOVEN_PROG_ABS));    break;
        case 3: hoven_run(F(HOVEN_PROG_SILICE)); break;
        default: break;
      }
    #endif
  }
}

#endif // GCODE_MACROS
