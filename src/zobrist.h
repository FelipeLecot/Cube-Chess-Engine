#ifndef ZOBRIST_H
#define ZOBRIST_H

/* TODO(rules-engine): Chess-Engine hashes 64 squares x piece x color x castling x en
 * passant file. A cube needs hashing over 6 faces x 64 squares x piece x per-face
 * facing direction, which isn't designed yet. This stub only proves the module
 * boundary exists. */
void initZobrist(void);

#endif
