/* qds - A minimal, modern data structure library in C
 * Copyright (C) 2026 - 2027 Yixiang Qiu. All rights reserved.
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

/* Unit test runner. Usage: ./unit [-jN] [suite]
 *
 * Each test/unit/<module>.c defines UTEST_SUITE(<module>). The Makefile
 * generates suites.h with one QDS_SUITE(<module>) line per file. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utest.h>

#define NTHREADS 4
#define NTHREADMAX 64

#define QDS_SUITE(name) extern UTEST_SUITE(name);
#include "suites.h"
#undef QDS_SUITE

int main(int argc, char *argv[])
{
    int nthreads = NTHREADS;
    const char *suite = "all";

    UTEST_INIT(UTF_STOPONASS | UTF_SHOWSUITE);

#define QDS_SUITE(name) UTEST_ADDSUITE(name);
#include "suites.h"
#undef QDS_SUITE

    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "-j", 2) == 0) {
            nthreads = atoi(argv[i] + 2);
            if (nthreads <= 0 || nthreads > NTHREADMAX) {
                fprintf(stderr, "invalid number of threads: %s\n", argv[i] + 2);
                return EXIT_FAILURE;
            }
        } else {
            suite = argv[i];
        }
    }

    if (strcmp(suite, "all") == 0) {
        /* All suites: suite results only. */
        UTEST_ADDFLAG(UTF_STOPONCASE);
        UTEST_RUNSUITES_THREAD(nthreads);
    } else {
        /* One suite: every case result, passed ones included. */
        UTEST_ADDFLAG(UTF_SHOWCASE);
        if (UTEST_RUNSUITE(suite) != 0) {
            fprintf(stderr, "unknown test suite: %s\n", suite);
            UTEST_SHOWSUITES();
            UTEST_FINI();
            return EXIT_FAILURE;
        }
    }

    UTEST_FINI();
    return utest_ctx.cnfailed || utest_ctx.snfailed ? EXIT_FAILURE
                                                    : EXIT_SUCCESS;
}
