
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ERR(source) \
    (perror(source), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                         \
    do                                           \
    {                                            \
        int result = (func);                     \
        if (result != 0)                         \
        {                                        \
            fprintf(stderr, "%s: %s\n",          \
                    #func, strerror(result));    \
            exit(EXIT_FAILURE);                  \
        }                                        \
    } while (0)


// Dane zwiazane z licznikiem
typedef struct sharedData
{
    int L;
    int n;
    int checkedCount;

    pthread_mutex_t mxL;
    pthread_mutex_t mxCheckedCount;

} sharedData_t;


// Dane zwiazane z sygnalem
typedef struct argsSignal
{
    pthread_t tid;
    sigset_t mask;

    bool quitFlag;

    pthread_mutex_t mxQuitFlag;

} argsSignal_t;


// Indywidualne argumenty workera
typedef struct argsWorker
{
    pthread_t tid;
    unsigned int seed;

    sharedData_t *shared;
    argsSignal_t *signal;

} argsWorker_t;


void *signal_handling(void *voidArgs)
{
    argsSignal_t *args = voidArgs;

    int signo;

    HANDLE_ERR(sigwait(&args->mask, &signo));

    HANDLE_ERR(pthread_mutex_lock(&args->mxQuitFlag));

    args->quitFlag = true;

    HANDLE_ERR(pthread_mutex_unlock(&args->mxQuitFlag));

    return NULL;
}


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    int M = rand_r(&args->seed) % 99 + 2;
    int lastL = 0;

    printf("M = %d\n", M);

    while (1)
    {
        // Sprawdzenie flagi STOP
        HANDLE_ERR(pthread_mutex_lock(
            &args->signal->mxQuitFlag));

        bool stop = args->signal->quitFlag;

        HANDLE_ERR(pthread_mutex_unlock(
            &args->signal->mxQuitFlag));

        if (stop)
            break;

        // Pobranie aktualnego L
        HANDLE_ERR(pthread_mutex_lock(&args->shared->mxL));

        int currentL = args->shared->L;

        HANDLE_ERR(pthread_mutex_unlock(&args->shared->mxL));

        // Sprawdzanie podzielnosci
        if (currentL != lastL)
        {
            if (currentL % M == 0)
                printf("%d jest podzielne przez %d\n",
                       currentL, M);

            lastL = currentL;

            // Zgloszenie wykonania sprawdzenia
            HANDLE_ERR(pthread_mutex_lock(
                &args->shared->mxCheckedCount));

            args->shared->checkedCount++;

            HANDLE_ERR(pthread_mutex_unlock(
                &args->shared->mxCheckedCount));
        }
    }

    return NULL;
}


int main(int argc, char **argv)
{
    if (argc != 2)
        exit(EXIT_FAILURE);

    int n = atoi(argv[1]);

    if (n <= 0)
        exit(EXIT_FAILURE);

    // Inicjalizacja danych licznika
    sharedData_t shared = {
        .L = 1,
        .n = n,
        .checkedCount = 0,
        .mxL = PTHREAD_MUTEX_INITIALIZER,
        .mxCheckedCount = PTHREAD_MUTEX_INITIALIZER
    };

    // Inicjalizacja danych sygnalowych
    argsSignal_t signalArgs = {
        .quitFlag = false,
        .mxQuitFlag = PTHREAD_MUTEX_INITIALIZER
    };

    // Blokowanie SIGINT
    if (sigemptyset(&signalArgs.mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&signalArgs.mask, SIGINT) == -1)
        ERR("sigaddset");

    HANDLE_ERR(pthread_sigmask(
        SIG_BLOCK, &signalArgs.mask, NULL));

    // Watek sygnalowy
    HANDLE_ERR(pthread_create(
        &signalArgs.tid, NULL,
        signal_handling, &signalArgs));

    // Alokacja argumentow workerow
    argsWorker_t *args = malloc(n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");

    srand(time(NULL));

    for (int i = 0; i < n; i++)
    {
        args[i].seed = rand();

        args[i].shared = &shared;
        args[i].signal = &signalArgs;

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }

    struct timespec req = {
        .tv_sec = 0,
        .tv_nsec = 100000000L
    };

    bool stop = false;

    // Odliczanie
    while (!stop)
    {
        if (nanosleep(&req, NULL) == -1)
            ERR("nanosleep");

        while (1)
        {
            // Sprawdzenie flagi STOP
            HANDLE_ERR(pthread_mutex_lock(
                &signalArgs.mxQuitFlag));

            stop = signalArgs.quitFlag;

            HANDLE_ERR(pthread_mutex_unlock(
                &signalArgs.mxQuitFlag));

            if (stop)
                break;

            // Sprawdzenie liczby workerow
            HANDLE_ERR(pthread_mutex_lock(
                &shared.mxCheckedCount));

            if (shared.checkedCount == shared.n)
            {
                // Zajecie drugiego mutexa
                HANDLE_ERR(pthread_mutex_lock(&shared.mxL));

                shared.L++;

                shared.checkedCount = 0;

                HANDLE_ERR(pthread_mutex_unlock(&shared.mxL));

                HANDLE_ERR(pthread_mutex_unlock(
                    &shared.mxCheckedCount));

                break;
            }

            HANDLE_ERR(pthread_mutex_unlock(
                &shared.mxCheckedCount));
        }
    }

    // Dolaczenie workerow
    for (int i = 0; i < n; i++)
        HANDLE_ERR(pthread_join(args[i].tid, NULL));

    HANDLE_ERR(pthread_join(signalArgs.tid, NULL));

    // Niszczenie wszystkich mutexow
    HANDLE_ERR(pthread_mutex_destroy(&shared.mxL));

    HANDLE_ERR(pthread_mutex_destroy(&shared.mxCheckedCount));

    HANDLE_ERR(pthread_mutex_destroy(&signalArgs.mxQuitFlag));

    free(args);

    printf("\nKoniec programu\n");

    return EXIT_SUCCESS;
}
