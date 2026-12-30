# quProtocol

## §1 Where it comes from
Allen & Heath's published "Qu Mixer MIDI Protocol", V1.9 or later. The parser takes bytes in any pieces, running status included, and ignores active sensing inside a message.

## §2 Meters
830 numbers for the Qu-24, 590 for the Qu-16 and 790 for the others, each 16 bits less 0x8000, in 1/256 dBu, packed eight bytes to seven. **The low byte comes first**; the document's example has it the other way round. -110 is silence, +18 clips, and 0.05 in a reduction meter is none.

| Qu-24 | Qu-16 | Qu-32, Pac, SB | |
|---|---|---|---|
| 0 | 0 | 0 | inputs of 10; the first 24 at most |
| 240 | 240 | 240 | 3 stereo inputs of 20 |
| | | 320 | inputs 25 to 32 |
| 480 | 320 | 400 | mixes 1 to 4 |
| 520 | 360 | 440 | stereo mixes 5-6 to 9-10, LR |
| 600 | | 520 | groups of 20 |
| 640 | | 600 | matrix |
| 680 | 440 | 640 | PAFL left and right; the analyser 16 (left) and 47 (right) further on |
| 758 | 518 | 718 | FX 1 to 4, 18 each |

Only the Qu-24's column has been seen from a mixer. The rest adds up the document's blocks, whose first column is headed Qu-24 twice: by its 16 inputs it is the Qu-16's. As a wrong meter is worse than none, another number of them than the model's shows none, and the Meters page says how many came.

## §3 Indexes, and groups
The state gives most settings index 0 where the document says 7; both are taken, and 7 is sent. DCA and mute group membership is a message a group, kept here as four bits.

## §4 Between copies of this program
Two private messages (manufacturer 0x7D) on the relay only, never to a mixer: a greeting with the lock and the mixer's address, and a change of the lock.
