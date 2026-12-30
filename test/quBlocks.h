/*
 * QuPanel - a mixer in software, for the tests.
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
// Notes: Docs/code-notes/tests.md - "// notes §k" refers there.

#ifndef QU_BLOCKS_H
#define QU_BLOCKS_H

#include "quModel.h"

// The meters each model sends, block by block, as Allen & Heath's document lists them. Kept apart from quModel.c's own offsets, to check them: notes §4
typedef struct {
    int first, count;           // the first's channel, or what the block is
    int size;
} tQuBlock;

#define QU_BLOCKS        (12)
#define BLOCK_UNUSED     (-1)
#define BLOCK_MONITOR    (-2)
#define BLOCK_END        {0, 0, 0}

static const tQuBlock kQuBlocks[QU_MODELS][QU_BLOCKS] = {
    {BLOCK_END},
    {
        {eQuIn1, 16, 10},      {BLOCK_UNUSED, 80,  1}, {eQuSt1,         3, 20}, {BLOCK_UNUSED, 20,  1}, {eQuMix1, 4, 10}, {eQuMix5, 4, 20}, {BLOCK_MONITOR, 1, 78}, {eQuFx1,        4, 18}, BLOCK_END},
    {
        {eQuIn1, 24, 10},      {eQuSt1,        3, 20}, {BLOCK_UNUSED, 180,  1}, {eQuMix1,       4, 10}, {eQuMix5, 4, 20}, {eQuGrp1, 2, 20}, {eQuMtx1,       2, 20}, {BLOCK_MONITOR, 1, 78}, {eQuFx1,        4, 18}, BLOCK_END},
#define QU_BIG                                                                                                                                                                                                    \
   {                                                                                                                                                                                                              \
       {eQuIn1, 24, 10}, {eQuSt1,        3, 20}, {BLOCK_UNUSED,  20,  1}, {eQuIn1 + 24,   8, 10}, {eQuMix1, 4, 10}, {eQuMix5, 4, 20}, {eQuGrp1,       4, 20}, {eQuMtx1,       2, 20}, {BLOCK_MONITOR, 1, 78},{eQuFx1, 4, 18}, BLOCK_END \
   }
    QU_BIG, QU_BIG, QU_BIG};

#endif
