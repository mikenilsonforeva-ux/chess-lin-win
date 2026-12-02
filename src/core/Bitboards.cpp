#include "core/Bitboards.h"

namespace chess {

AttackTables::AttackTables()
{
    // Направления (df, dr) в порядке индексов ray[].
    static const int df[8] = {0, 1, 1, -1, 0, -1, -1, 1};
    static const int dr[8] = {1, 1, 0, 1, -1, -1, 0, -1};

    for (int s = 0; s < 64; ++s) {
        const int f = fileOf(s), r = rankOf(s);
        knight[s] = king[s] = pawn[White][s] = pawn[Black][s] = 0;
        for (int d = 0; d < 8; ++d)
            ray[d][s] = 0;

        static const int kn[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
        for (const auto &o : kn) {
            const int nf = f + o[0], nr = r + o[1];
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8)
                knight[s] |= bit(makeSquare(nf, nr));
        }

        for (int a = -1; a <= 1; ++a)
            for (int b = -1; b <= 1; ++b) {
                if (!a && !b)
                    continue;
                const int nf = f + a, nr = r + b;
                if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8)
                    king[s] |= bit(makeSquare(nf, nr));
            }

        for (int a = -1; a <= 1; a += 2) {
            if (f + a >= 0 && f + a < 8) {
                if (r + 1 < 8) pawn[White][s] |= bit(makeSquare(f + a, r + 1));
                if (r - 1 >= 0) pawn[Black][s] |= bit(makeSquare(f + a, r - 1));
            }
        }

        for (int d = 0; d < 8; ++d) {
            int nf = f + df[d], nr = r + dr[d];
            while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                ray[d][s] |= bit(makeSquare(nf, nr));
                nf += df[d];
                nr += dr[d];
            }
        }
    }
}

const AttackTables kAttackTables;

} // namespace chess
