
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

    int *pL;

} argsWorker_t;


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    int M = rand_r(&args->seed) % 99 + 2;

    printf("M = %d\n", M);

    int lastL = 0;

    while (1)
    {
        int currentL = *args->pL;

        if (currentL != lastL)
        {
            if (currentL % M == 0)
            {
                printf("%d jest podzielne przez %d\n",
                       currentL, M);
            }

            lastL = currentL;
        }
    }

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

    int L = 1;

    argsWorker_t *args = malloc(n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");

    srand(time(NULL));

    // Tworzenie watkow
    for (int i = 0; i < n; i++)
    {
        args[i].seed = rand();
        args[i].pL = &L;

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }

    // Czas spania: 100 ms
    struct timespec req = {
        .tv_sec = 0,
        .tv_nsec = 100000000L
    };

    // Odliczanie
    while (1)
    {
        if (nanosleep(&req, NULL) == -1)
            ERR("nanosleep");

        L++;
    }

    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(args[i].tid, NULL));
    }

    free(args);

    return EXIT_SUCCESS;
}


//2 wersja -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------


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


// Dane wspoldzielone
typedef struct sharedData
{
    int L;

} sharedData_t;


// Indywidualne argumenty workera
typedef struct argsWorker
{
    pthread_t tid;
    unsigned int seed;

    sharedData_t *shared;

} argsWorker_t;


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    int M = rand_r(&args->seed) % 99 + 2;

    printf("M = %d\n", M);

    int lastL = 0;

    while (1)
    {
        int currentL = args->shared->L;

        if (currentL != lastL)
        {
            if (currentL % M == 0)
            {
                printf("%d jest podzielne przez %d\n",
                       currentL, M);
            }

            lastL = currentL;
        }
    }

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

    // Inicjalizacja wspolnych danych
    sharedData_t shared = {
        .L = 1
    };

    // Alokacja indywidualnych argumentow
    argsWorker_t *args = malloc(n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");

    srand(time(NULL));

    // Tworzenie watkow
    for (int i = 0; i < n; i++)
    {
        args[i].seed = rand();
        args[i].shared = &shared;

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }

    // Czas spania: 100 ms
    struct timespec req = {
        .tv_sec = 0,
        .tv_nsec = 100000000L
    };

    // Odliczanie
    while (1)
    {
        if (nanosleep(&req, NULL) == -1)
            ERR("nanosleep");

        shared.L++;
    }

    // Oczekiwanie na watki
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(args[i].tid, NULL));
    }

    free(args);

    return EXIT_SUCCESS;
}
  
