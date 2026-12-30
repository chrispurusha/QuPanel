/*
 * QuPanel - what the mixer's numbers mean.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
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
 */
// Notes: Docs/code-notes/quLaws.md - "// notes §k" refers there.

#ifndef QU_LAWS_H
#define QU_LAWS_H

#include <stddef.h>

#include "quModel.h"

// Notes: Docs/code-notes/quLaws.md. A value is what the mixer sends, 0 .. 127
#define QU_MINUS_INFINITY    (-1000.0)

double qu_fader_db(int value);                  // QU_MINUS_INFINITY at 0
double qu_frequency(int value);
double qu_width(int value);                     // octaves
double qu_eq_db(int value);
double qu_gate_threshold(int value);
double qu_gate_depth(int value);
double qu_comp_threshold(int value);
double qu_comp_ratio(int value);                // INFINITY at the top
double qu_comp_gain(int value);

const char * qu_label(int id);
const char * qu_full_label(int id);             // by itself: "Gate threshold"; an EQ band's without the band
bool qu_is_switch(int id);                      // two values: a press turns it over
int qu_top(int channel, int id);                // the most it goes to
int qu_middle(int id);                          // where a double click puts it, -1 nowhere
void qu_text(int channel, int id, int value, char * out, size_t length);
const char * qu_comp_type(int value);
const char * qu_band_name(int band);            // of the GEQ

// notes §2: dB at a frequency
double qu_peq_response(const tQuModel * model, int channel, double hertz);
double qu_hpf_response(const tQuModel * model, int channel, double hertz);
double qu_band_response(const tQuModel * model, int channel, int band, double hertz); // 0 LF .. 3 HF

int qu_band_id(int band, int part);                                                   // part: 0 gain, 1 frequency, 2 width, 3 type (LF and HF alone, else -1)

#define QU_SHELF    (6)

#endif
