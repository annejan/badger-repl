// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
// The listener against the film: is its beat the demo's? Bytes get lost and broken, and
// it looks only 79 times a second, as the app does.
//   desktop/badger --wire 170 wire.txt; line wire.txt
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../src/line.h"

static int play(const char* path, int harm) {  // harm: so many bytes in 1000
    FILE* f = fopen(path, "r");
    if (!f) return 1;
    line_t l = {0};
    char   text[200];
    int    frame, step, phase, events = 0, sent = 0, judged = 0, wrong_state = 0;
    double worst = 0, sum = 0, look = 0;
    unsigned char queue[4096];
    int    queued = 0;
    srand(1);
    while (fgets(text, sizeof(text), f)) {
        char hex[128] = "";
        if (sscanf(text, "%d %d %d %127s", &frame, &step, &phase, hex) < 3) continue;
        const double now = frame / 60.;
        while (look < now) {  // what came before this frame
            for (int i = 0; i < queued; i++) events += line_byte(&l, queue[i], look) != 0;
            queued = 0, look += 1 / 79.;
        }
        for (int i = 0; hex[i] && hex[i + 1]; i += 2) {
            unsigned b;
            sscanf(hex + i, "%2x", &b);
            if (i % 12 == 2) sent += b == LINE_EVENT;
            if (rand() % 1000 < harm) {
                if (rand() % 2) continue;
                b ^= 1u << rand() % 8;
            }
            queue[queued++] = (unsigned char)b;
        }
        double    beat  = 0;
        const int state = line_now(&l, now, &beat);
        if (now < 1) continue;
        if ((state == LINE_MUSIC) != (step >= 0)) wrong_state++;
        else if (step >= 0) {
            double off = fabs(remainder(beat - (step / 4 + phase / 256.), 4));
            judged++, sum += off, worst = off > worst ? off : worst;
        }
    }
    fclose(f);
    printf("harm %2d/1000: %d frames with music, off by %.3f beats, worst %.3f; %d frames in the wrong state; %d of %d events; %u messages, %u bytes thrown away\n", harm, judged,
           sum / (judged ? judged : 1), worst, wrong_state, events, sent, l.good, l.bad);
    return harm == 0 && (events != sent || worst > .25 || wrong_state > 20 || judged < 1000);
}
int main(int argc, char** argv) {
    return argc < 2 ? 2 : play(argv[1], 0) | play(argv[1], 20) | play(argv[1], 100);
}
