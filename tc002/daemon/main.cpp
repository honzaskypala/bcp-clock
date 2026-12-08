// BCP Clock daemon for the Ulanzi TC002: entry point
// (c) 2025 Honza Skýpala
// WTFPL license applies

#include <stdio.h>
#include <string.h>

#ifndef BCP_VERSION
#define BCP_VERSION "dev"
#endif

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        printf("bcpd " BCP_VERSION "\n");
        return 0;
    }
    fprintf(stderr, "Usage: %s --version\n", argv[0]);
    return 1;
}
