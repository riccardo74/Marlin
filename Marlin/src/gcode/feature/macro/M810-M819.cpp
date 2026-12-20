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
  // M108 (emergency parser) or the LCD item "Annulla programma" abort: heater off, timer stopped.
  bool hoven_abort = false;
  bool hoven_active = false;            // a program (or its scheduled start) is running
  static millis_t hoven_end_ms = 0;     // requested end time (M815 E), 0 = none

  // Software clock (seconds of the day), set by the host on connect (M816) or from the LCD.
  bool hoven_clock_ok = false;
  static uint32_t hv_clock_base = 0;
  static millis_t hv_clock_ref = 0;
  uint32_t hoven_now() { return (hv_clock_base + (millis() - hv_clock_ref) / 1000UL) % 86400UL; }
  void hoven_set_clock(const uint32_t sec) { hv_clock_base = sec % 86400UL; hv_clock_ref = millis(); hoven_clock_ok = true; }

  void hoven_lcd_abort() { hoven_abort = true; wait_for_heatup = false; TERN_(HAS_RESUME_CONTINUE, wait_for_user = false); }

  static const uint8_t hv_temp[4] = HOVEN_PROG_TEMPS;
  static const uint32_t hv_hold[4] = HOVEN_PROG_HOLDS;
  // Estimated total duration: 10 min of settle pauses + ramp (T-15)/3.5 min + hold
  static uint32_t hoven_duration_s(const uint8_t i) { return (10UL + (hv_temp[i] - 15) * 2UL / 7UL) * 60UL + hv_hold[i]; }

  static FSTR_P hoven_prog(const uint8_t i) {
    switch (i) {
      case 0:  return F(HOVEN_PROG_PLA);
      case 1:  return F(HOVEN_PROG_PETG);
      case 2:  return F(HOVEN_PROG_ABS);
      default: return F(HOVEN_PROG_SILICE);
    }
  }

  // "M0 S<sec> <msg>" lines of a program are timed waits that no "Continue"
  // (host prompt or LCD click) can skip: only an abort ends them early.
  // The main hold (> 10 min) is stretched up to 30 min to meet a requested end time.
  static void hoven_wait(const char *args) {
    char *msg;
    const uint32_t sec = strtoul(args, &msg, 10);
    while (*msg == ' ') msg++;
    KEEPALIVE_STATE(IN_PROCESS);
    millis_t end_ms = millis() + sec * 1000UL;
    if (hoven_end_ms && sec > 600) {
      const int32_t extra = int32_t(hoven_end_ms - end_ms);
      if (extra > 0) end_ms += _MIN(extra, 1800000L);
    }
    millis_t next_ms = millis();
    while (!hoven_abort && PENDING(millis(), end_ms)) {
      if (ELAPSED(millis(), next_ms)) {
        next_ms = millis() + 60000UL;
        const uint32_t left = (end_ms - millis() + 59999UL) / 60000UL;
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
    hoven_active = true;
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
    hoven_active = false;
    hoven_end_ms = 0;
  }

  // Find "<letter><number>" in a string argument (M815/M816 use string_arg like the macros)
  static bool hv_arg(const char *s, const char L, long &v) {
    for (; *s; s++)
      if ((*s == L || *s == L + 32) && s[1] >= '0' && s[1] <= '9') { v = strtol(s + 1, nullptr, 10); return true; }
    return false;
  }

  static void hv_echo_time(PGM_P const label, const uint32_t t) {
    char s[8];
    sprintf_P(s, PSTR("%02u:%02u"), unsigned(t / 3600), unsigned(t / 60 % 60));
    SERIAL_ECHOPGM_P(label); SERIAL_ECHOLN(s);
  }

  /**
   * M815 P<1-4> E<hhmm> : run program P so that it ends at hh:mm
   * M815 P<1-4> A<hhmm> : start program P at hh:mm
   * M815 P<1-4> D<min>  : start program P in <min> minutes (no clock needed)
   * The wait before the start is a countdown that only an abort can end.
   */
  static void hoven_schedule(const char *args) {
    long p = 0, t = 0;
    if (!hv_arg(args, 'P', p) || p < 1 || p > 4) {
      SERIAL_ECHOLNPGM("Hoven: uso M815 P1-4 E<hhmm> | A<hhmm> | D<min>");
      return;
    }
    const uint8_t i = p - 1;
    const uint32_t dur = hoven_duration_s(i);
    uint32_t delay_s, end_off;
    const bool by_end = hv_arg(args, 'E', t);
    if (by_end || hv_arg(args, 'A', t)) {
      if (!hoven_clock_ok) {
        SERIAL_ECHOLNPGM("Hoven: ora non impostata (M816 o menu)");
        GcodeSuite::process_subcommands_now(F("M117 Ora non impostata"));
        return;
      }
      if (t < 0 || t / 100 > 23 || t % 100 > 59) { SERIAL_ECHOLNPGM("Hoven: orario non valido"); return; }
      const uint32_t target = (t / 100) * 3600UL + (t % 100) * 60UL,
                     diff = (target + 86400UL - hoven_now()) % 86400UL;
      if (by_end) {
        delay_s = diff > dur ? diff - dur : 0;
        end_off = _MAX(diff, dur);
        hoven_end_ms = millis() + diff * 1000UL;
        if (diff < dur) SERIAL_ECHOLNPGM("Hoven: tempo insufficiente, parto subito");
      }
      else {
        delay_s = diff;
        end_off = diff + dur;
      }
    }
    else if (hv_arg(args, 'D', t) && t >= 0) {
      delay_s = t * 60UL;
      end_off = delay_s + dur;
    }
    else {
      SERIAL_ECHOLNPGM("Hoven: uso M815 P1-4 E<hhmm> | A<hhmm> | D<min>");
      return;
    }

    hoven_abort = false;
    hoven_active = true;
    if (hoven_clock_ok) {
      hv_echo_time(PSTR("Hoven: avvio alle "), (hoven_now() + delay_s) % 86400UL);
      hv_echo_time(PSTR("Hoven: fine prevista alle "), (hoven_now() + end_off) % 86400UL);
    }
    if (delay_s) {
      // Target 1C while waiting: the heater stays off, but hosts (and the soliserver
      // shutdown service) see the oven as busy until the program has finished.
      GcodeSuite::process_subcommands_now(F("M140 S1"));
      char a[40];
      if (hoven_clock_ok) {
        const uint32_t st = (hoven_now() + delay_s) % 86400UL;
        sprintf_P(a, PSTR("%lu Avvio %02u:%02u"), (unsigned long)delay_s, unsigned(st / 3600), unsigned(st / 60 % 60));
      }
      else
        sprintf_P(a, PSTR("%lu Attesa avvio"), (unsigned long)delay_s);
      hoven_wait(a);
    }
    if (hoven_abort) {
      hoven_abort = false;
      hoven_active = false;
      hoven_end_ms = 0;
      GcodeSuite::process_subcommands_now(F("M140 S0\nM117 Programma annullato"));
      return;
    }
    hoven_run(hoven_prog(i));
  }

  // M816 S<sec of day> | T<hhmm> : set the clock; M816 : report it
  static void hoven_clock_cmd(const char *args) {
    long v;
    if (hv_arg(args, 'S', v) && v >= 0) hoven_set_clock(v);
    else if (hv_arg(args, 'T', v) && v >= 0 && v / 100 < 24 && v % 100 < 60) hoven_set_clock((v / 100) * 3600UL + (v % 100) * 60UL);
    if (hoven_clock_ok) hv_echo_time(PSTR("Hoven: ora "), hoven_now());
    else SERIAL_ECHOLNPGM("Hoven: ora non impostata");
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
  #if ENABLED(HOVEN_PROGRAMS)
    if (index == 5) { hoven_schedule(parser.string_arg); return; }   // M815
    if (index == 6) { hoven_clock_cmd(parser.string_arg); return; }  // M816
  #endif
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
      else if (index < 4) hoven_run(hoven_prog(index));
    #endif
  }
}

#endif // GCODE_MACROS
