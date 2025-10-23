#define _DEFAULT_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/select.h>

int main(int argc, char *argv[])
{
    char buff[1024];
    int cnt, i;

    if (argc < 2)
    {
        fprintf(stderr, "usage %s N\n", argv[0]);
        return 1;
    }

    cnt = (int)atol(argv[1]);
    snprintf(buff, sizeof(buff), "%%%dd\n", 8 * cnt);

    for (i = 0; i < cnt; i++)
    {
        printf(buff, cnt);
        fflush(stdout);

        struct timeval tv = {.tv_sec = 1, .tv_usec = 0};
        select(0, NULL, NULL, NULL, &tv);
    }
    return 0;
}
