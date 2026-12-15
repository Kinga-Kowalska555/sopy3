
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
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
    int n;
    int checkedCount;

    pthread_mutex_t mx;

    bool quitFlag;
    sigset_t mask;

} sharedData_t;


// Indywidualne argumenty workera
typedef struct argsWorker
{
    pthread_t tid;
    unsigned int seed;

    sharedData_t *shared;

} argsWorker_t;


// Watek obslugujacy SIGINT
void *signal_handling(void *voidArgs)
{
    sharedData_t *shared = voidArgs;

    int signo;

    HANDLE_ERR(sigwait(&shared->mask, &signo));

    HANDLE_ERR(pthread_mutex_lock(&shared->mx));

    shared->quitFlag = true;

    HANDLE_ERR(pthread_mutex_unlock(&shared->mx));

    return NULL;
}


// Watek sprawdzajacy podzielnosc
void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    int M = rand_r(&args->seed) % 99 + 2;

    printf("M = %d\n", M);

    int lastL = 0;

    while (1)
    {
        HANDLE_ERR(pthread_mutex_lock(
            &args->shared->mx));

        // Sprawdzenie flagi STOP
        if (args->shared->quitFlag)
        {
            HANDLE_ERR(pthread_mutex_unlock(
                &args->shared->mx));

            break;
        }

        int currentL = args->shared->L;

        if (currentL != lastL)
        {
            if (currentL % M == 0)
            {
                printf("%d jest podzielne przez %d\n",
                       currentL, M);
            }

            lastL = currentL;

            args->shared->checkedCount++;
        }

        HANDLE_ERR(pthread_mutex_unlock(
            &args->shared->mx));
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
        .L = 1,
        .n = n,
        .checkedCount = 0,
        .mx = PTHREAD_MUTEX_INITIALIZER,
        .quitFlag = false
    };

    // Przygotowanie maski sygnalow
    if (sigemptyset(&shared.mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&shared.mask, SIGINT) == -1)
        ERR("sigaddset");

    // Blokowanie SIGINT przed utworzeniem watkow
    HANDLE_ERR(pthread_sigmask(
        SIG_BLOCK, &shared.mask, NULL));

    // Utworzenie watku sygnalowego
    pthread_t signalTid;

    HANDLE_ERR(pthread_create(
        &signalTid, NULL, signal_handling, &shared));

    // Alokacja indywidualnych argumentow
    argsWorker_t *args = malloc(n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");

    srand(time(NULL));

    // Tworzenie workerow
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
    bool stop = false;

    while (!stop)
    {
        if (nanosleep(&req, NULL) == -1)
            ERR("nanosleep");

        while (1)
        {
            HANDLE_ERR(pthread_mutex_lock(&shared.mx));

            // Sprawdzenie flagi STOP
            if (shared.quitFlag)
            {
                stop = true;

                HANDLE_ERR(pthread_mutex_unlock(
                    &shared.mx));

                break;
            }

            // Wszyscy sprawdzili aktualne L
            if (shared.checkedCount == shared.n)
            {
                shared.L++;
                shared.checkedCount = 0;

                HANDLE_ERR(pthread_mutex_unlock(
                    &shared.mx));

                break;
            }

            HANDLE_ERR(pthread_mutex_unlock(&shared.mx));
        }
    }

    // Oczekiwanie na wszystkich workerow
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(args[i].tid, NULL));
    }

    // Oczekiwanie na watek sygnalowy
    HANDLE_ERR(pthread_join(signalTid, NULL));

    // Zwalnianie zasobow
    HANDLE_ERR(pthread_mutex_destroy(&shared.mx));

    free(args);

    printf("\nWszystkie watki zostaly zakonczone.\n");

    return EXIT_SUCCESS;
}
