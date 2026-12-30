# quModel

## §1 Everything stands alone
The connection's thread writes and any thread reads, with no lock: each value is an atomic of its own, and no two have to agree. -1 is "not heard".

## §2 What may be sent
`qu_may_edit()` is a list of what each kind of channel has. An id outside it cannot be sent by any path, which is what keeps undocumented settings and a slip in the window from reaching the mixer.

## §3 What each model has

| | Qu-16 | Qu-24 | Qu-32, Pac, SB |
|---|---|---|---|
| Inputs | 16 | 24 | 32 |
| Stereo inputs, FX returns | 3, 4 | 3, 4 | 3, 4 |
| FX sends | 2 | 4 | 4 |
| Mixes, with LR | 8 | 8 | 8 |
| Groups, matrix | none | 2, 2 | 4, 2 |
| DCAs, mute groups | 4, 4 | 4, 4 | 4, 4 |

From the published document; the Qu-24's is seen on one. The Pac and the SB have fewer sockets than this, and the rest of their inputs come over dSNAKE. `NULL` for a model means what any Qu has, for what is settled with no mixer there, such as a project's automation; the link still refuses what the connected one has not.
