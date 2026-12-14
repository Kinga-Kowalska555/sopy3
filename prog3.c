
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#define DEFAULT_ARRAYSIZE 10
#define DELETED_ITEM -1

#define ERR(source) \
    (perror(source), fprintf(stderr, "%s:%d\n", \
    __FILE__, __LINE__), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                                      \
    do                                                        \
    {                                                         \
        int result = (func);                                  \
        if (result != 0)                                      \
        {                                                     \
            fprintf(stderr, "%s: %s (%s:%d)\n",                \
                    #func, strerror(result),                  \
                    __FILE__, __LINE__);                      \
            exit(EXIT_FAILURE);                               \
        }                                                     \
    } while (0)


typedef struct argsSignalHandler
{
    pthread_t tid;

    int arraySize;
    int arrayCount;
    int *array;

    pthread_mutex_t mxArray;

    sigset_t mask;

    bool quitFlag;
    pthread_mutex_t mxQuitFlag;

} argsSignalHandler_t;


void *signal_handling(void *voidArgs)
{
    argsSignalHandler_t *args = voidArgs;

    int signo;

    srand(time(NULL));

    while (true)
    {
        HANDLE_ERR(sigwait(&args->mask, &signo));

        switch (signo)
        {
            case SIGINT:
            {
                HANDLE_ERR(pthread_mutex_lock(&args->mxArray));

                if (args->arrayCount > 0)
                {
                    // Losowanie indeksu logicznego
                    int index = rand() % args->arrayCount;

                    int curIndex = -1;
                    int i = -1;

                    // Szukanie indeksu fizycznego
                    while (curIndex != index)
                    {
                        i++;

                        if (args->array[i] != DELETED_ITEM)
                            curIndex++;
                    }

                    // Usuniecie elementu
                    args->array[i] = DELETED_ITEM;

                    args->arrayCount--;
                }

                HANDLE_ERR(pthread_mutex_unlock(&args->mxArray));

                break;
            }

            case SIGQUIT:
            {
                HANDLE_ERR(pthread_mutex_lock(&args->mxQuitFlag));

                args->quitFlag = true;

                HANDLE_ERR(pthread_mutex_unlock(&args->mxQuitFlag));

                return NULL;
            }

            default:
            {
                fprintf(stderr, "Unexpected signal %d\n", signo);
                exit(EXIT_FAILURE);
            }
        }
    }

    return NULL;
}


int main(int argc, char **argv)
{
    // Utworzenie wspolnej struktury
    argsSignalHandler_t args = {
        .arraySize = DEFAULT_ARRAYSIZE,
        .quitFlag = false,
        .mxArray = PTHREAD_MUTEX_INITIALIZER,
        .mxQuitFlag = PTHREAD_MUTEX_INITIALIZER
    };

    // Odczyt argumentow bezposrednio w main
    if (argc >= 2)
    {
        args.arraySize = atoi(argv[1]);

        if (args.arraySize <= 0)
        {
            fprintf(stderr, "Invalid array size\n");
            exit(EXIT_FAILURE);
        }
    }

    args.arrayCount = args.arraySize;

    // Alokacja tablicy
    args.array = malloc(sizeof(int) * args.arraySize);

    if (args.array == NULL)
        ERR("malloc");

    // Inicjalizacja tablicy
    for (int i = 0; i < args.arraySize; i++)
    {
        args.array[i] = i + 1;
    }

    // Przygotowanie zbioru sygnalow
    if (sigemptyset(&args.mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&args.mask, SIGINT) == -1)
        ERR("sigaddset");

    if (sigaddset(&args.mask, SIGQUIT) == -1)
        ERR("sigaddset");

    // Blokowanie sygnalow przed utworzeniem workera
    HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &args.mask, NULL));

    // Utworzenie watku sygnalowego
    HANDLE_ERR(pthread_create(&args.tid, NULL,
                              signal_handling, &args));

    // Glowna petla programu
    while (true)
    {
        // Sprawdzenie flagi STOP
        HANDLE_ERR(pthread_mutex_lock(&args.mxQuitFlag));

        bool stop = args.quitFlag;

        HANDLE_ERR(pthread_mutex_unlock(&args.mxQuitFlag));

        if (stop)
            break;

        // Wypisywanie tablicy
        HANDLE_ERR(pthread_mutex_lock(&args.mxArray));

        printf("[");

        for (int i = 0; i < args.arraySize; i++)
        {
            if (args.array[i] != DELETED_ITEM)
                printf(" %d", args.array[i]);
        }

        printf(" ]\n");

        HANDLE_ERR(pthread_mutex_unlock(&args.mxArray));

        sleep(1);
    }

    // Oczekiwanie na zakonczenie workera
    HANDLE_ERR(pthread_join(args.tid, NULL));

    // Zniszczenie mutexow
    HANDLE_ERR(pthread_mutex_destroy(&args.mxArray));
    HANDLE_ERR(pthread_mutex_destroy(&args.mxQuitFlag));

    // Zwolnienie tablicy
    free(args.array);

    return EXIT_SUCCESS;
}
