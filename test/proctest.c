#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "proclaunch.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <time.h>
#endif

#define ARG_TRICKY "hello \"big\" world\\"
#define ARG_EMPTY  ""
#define ARG_DIR    "C:\\my dir\\"

static int g_failed = 0;

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {
    }
#endif
}

static void report(const char *name, int ok, const char *detail) {
    printf("[%s] %s", ok ? " OK " : "FAIL", name);
    if (detail != NULL && detail[0] != '\0') printf(" (%s)", detail);
    printf("\n");
    if (!ok) g_failed = 1;
}

static void test_background(const char *self) {
    const char *args[] = {self, "--child", "42", "1000", NULL};
    pl_process p;
    int code = -1, iterations = 0, r;
    char msg[128];

    if (pl_start(args, &p) != 0) {
        report("1. Запуск в фоне, pl_poll", 0, "pl_start вернула ошибку");
        return;
    }
    while ((r = pl_poll(&p, &code)) == 0 && iterations < 100) {
        iterations++;
        sleep_ms(100);
    }
    if (r == 0) pl_wait(&p, &code);

    snprintf(msg, sizeof msg, "итераций: %d, код: %d", iterations, code);
    report("1. Запуск в фоне, pl_poll", r == 1 && iterations > 3 && code == 42, msg);
}

static void test_wait(const char *self) {
    const char *args[] = {self, "--child", "7", "300", NULL};
    pl_process p;
    int code = -1;
    char msg[64];

    if (pl_start(args, &p) != 0 || pl_wait(&p, &code) != 0) {
        report("2. pl_wait и код возврата", 0, "ошибка запуска или ожидания");
        return;
    }
    snprintf(msg, sizeof msg, "код: %d", code);
    report("2. pl_wait и код возврата", code == 7, msg);
}

static void test_args(const char *self) {
    const char *args[] = {self, "--argcheck", ARG_TRICKY, ARG_EMPTY, ARG_DIR, NULL};
    pl_process p;
    int code = -1;
    char msg[64];

    if (pl_start(args, &p) != 0 || pl_wait(&p, &code) != 0) {
        report("3. Аргументы с пробелами и кавычками", 0, "ошибка запуска или ожидания");
        return;
    }
    snprintf(msg, sizeof msg, "код проверки ребёнка: %d", code);
    report("3. Аргументы с пробелами и кавычками", code == 0, msg);
}

static void test_missing(void) {
    const char *args[] = {"no_such_program_12345", NULL};
    pl_process p;
    int r = pl_start(args, &p);

    if (r == 0) {
        int code;
        pl_wait(&p, &code);
    }
    report("4. Несуществующая программа", r == -1, r == -1 ? "" : "pl_start вернула 0");
}

static void test_big_code(const char *self) {
    const char *args[] = {self, "--child", "300", "0", NULL};
    pl_process p;
    int code = -1;
    char msg[64];
#ifdef _WIN32
    const int expected = 300;
#else
    const int expected = 44;
#endif

    if (pl_start(args, &p) != 0 || pl_wait(&p, &code) != 0) {
        report("5. Код возврата 300", 0, "ошибка запуска или ожидания");
        return;
    }
    snprintf(msg, sizeof msg, "код: %d, ожидался: %d", code, expected);
    report("5. Код возврата 300", code == expected, msg);
}

int main(int argc, char *argv[]) {
    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        sleep_ms(atoi(argv[3]));
        return atoi(argv[2]);
    }

    if (argc >= 2 && strcmp(argv[1], "--argcheck") == 0) {
        if (argc != 5) return 10;
        if (strcmp(argv[2], ARG_TRICKY) != 0) return 11;
        if (strcmp(argv[3], ARG_EMPTY) != 0) return 12;
        if (strcmp(argv[4], ARG_DIR) != 0) return 13;
        return 0;
    }

#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    {
        const char *self = argv[0];

        test_background(self);
        test_wait(self);
        test_args(self);
        test_missing();
        test_big_code(self);
    }

    printf(g_failed ? "\nЕсть непройденные тесты.\n" : "\nВсе тесты пройдены.\n");
    return g_failed ? 1 : 0;
}