
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ERR(source) \
    (perror(source), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                              \
    do                                                \
    {                                                 \
        int result = (func);                          \
        if (result != 0)                              \
        {                                             \
            fprintf(stderr, "%s: %s\n",               \
                    #func, strerror(result));         \
            exit(EXIT_FAILURE);                       \
        }                                             \
    } while (0)


typedef struct argsWorker
{
    pthread_t tid;
    unsigned int seed;

} argsWorker_t;


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    // Losowanie mnoznika z zakresu 2-100; rand_r(&seed) % (max - min + 1) + min;
    int M = rand_r(&args->seed) % 99 + 2;

    printf("M = %d\n", M);

    return NULL;
}


int main(int argc, char **argv)
{
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s n\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int n = atoi(argv[1]);

    if (n <= 0)
    {
        fprintf(stderr, "Invalid thread count\n");
        exit(EXIT_FAILURE);
    }

    // Alokacja tablicy struktur
    argsWorker_t *args = malloc(n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");

    srand(time(NULL));

    // Tworzenie watkow
    for (int i = 0; i < n; i++)
    {
        args[i].seed = rand();

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }

    // Oczekiwanie na wszystkie watki
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(args[i].tid, NULL));
    }

    free(args);

    return EXIT_SUCCESS;
}
