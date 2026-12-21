#include <stdio.h>
#include "engine.h"

int main(void) {
    int choice = -1;

    while (1) {
        printf("\n============================================================\n");
        printf("  ITE 14: ESPORTS MATCHMAKING & LIVE LOBBY ENGINE\n");
        printf("============================================================\n");
        printf("  [1] Run Fast Live Demo Suite (for Oral Defense)\n");
        printf("  [2] Run Full Report Benchmark Suite (up to N = 10,000)\n");
        printf("  [0] Exit\n");
        printf("------------------------------------------------------------\n");
        printf("  Select an option: ");

        if (scanf("%d", &choice) != 1) {
            /* Clear invalid non-number input safely */
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) { }
            printf("  Invalid input. Please enter 0, 1, or 2.\n");
            continue;
        }

        if (choice == 0) {
            printf("  Exiting Esports Matchmaking Engine. Thank you for using!\n");
            break;
        } else if (choice == 1) {
            bench_run_all(1);
        } else if (choice == 2) {
            bench_run_all(0);
        } else {
            printf("  Please choose 0, 1, or 2.\n");
        }
    }

    return 0;
}
