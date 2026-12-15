#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ERR(source) \
    (perror(source), fprintf(stderr, "%s:%d\n", \
    __FILE__, __LINE__), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                          \
    do {                                          \
        int result = (func);                      \
        if (result != 0) {                        \
            fprintf(stderr, "%s: %s\n", #func,    \
                    strerror(result));            \
            exit(EXIT_FAILURE);                   \
        }                                         \
    } while (0)

#define MIN_N 8
#define MAX_N 256
#define MIN_M 1
#define MAX_M 16

typedef struct worker_args
{
    pthread_t tid;
    int id;
} worker_args;

void usage(char* pname)
{
    fprintf(stderr, "Usage: %s [8 <= N <= 256] [1 <= M <= 16]\n",
            pname);
    exit(EXIT_FAILURE);
}

void* worker_thread(void* void_args)
{
    worker_args* args = void_args;

    printf("Worker %d: Reporting for the night shift!\n",
           args->id);

    return NULL;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        usage(argv[0]);

    int n = atoi(argv[1]);
    int m = atoi(argv[2]);

    if (n < MIN_N || n > MAX_N ||
        m < MIN_M || m > MAX_M)
        usage(argv[0]);

    worker_args* workers = malloc(m * sizeof(worker_args));

    if (workers == NULL)
        ERR("malloc");

    for (int i = 0; i < m; i++)
    {
        workers[i].id = i + 1;

        HANDLE_ERR(pthread_create(&workers[i].tid, NULL,
                                  worker_thread, &workers[i]));
    }

    for (int i = 0; i < m; i++)
        HANDLE_ERR(pthread_join(workers[i].tid, NULL));

    free(workers);

    return EXIT_SUCCESS;
}
