
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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


// Dane wspoldzielone
typedef struct sharedData
{
    FILE *input;
    FILE *output;

    pthread_mutex_t mxInput;
    pthread_mutex_t mxOutput;

} sharedData_t;


// Indywidualne argumenty workera
typedef struct argsWorker
{
    pthread_t tid;

    int id;
    int processedCount;

    sharedData_t *shared;

} argsWorker_t;


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    int number;

    while (1)
    {
        // Pobranie liczby z pliku
        HANDLE_ERR(pthread_mutex_lock(
            &args->shared->mxInput));

        int result = fscanf(
            args->shared->input, "%d", &number);

        HANDLE_ERR(pthread_mutex_unlock(
            &args->shared->mxInput));

        // Koniec pliku
        if (result == EOF)
            break;

        // Niepoprawne dane
        if (result != 1)
        {
            fprintf(stderr, "Invalid input data\n");
            break;
        }


        // Obliczenia poza sekcja krytyczna
        long long square = (long long)number * number;


        // Zapis wyniku do pliku
        HANDLE_ERR(pthread_mutex_lock(
            &args->shared->mxOutput));

        if (fprintf(args->shared->output,
                    "Worker %d: %d -> %lld\n",
                    args->id, number, square) < 0)
        {
            ERR("fprintf");
        }

        HANDLE_ERR(pthread_mutex_unlock(
            &args->shared->mxOutput));

        args->processedCount++;
    }

    return NULL;
}


int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr,
                "Usage: %s n input output\n",
                argv[0]);

        exit(EXIT_FAILURE);
    }

    int n = atoi(argv[1]);

    if (n <= 0)
        exit(EXIT_FAILURE);


    // Inicjalizacja danych wspoldzielonych
    sharedData_t shared = {
        .mxInput = PTHREAD_MUTEX_INITIALIZER,
        .mxOutput = PTHREAD_MUTEX_INITIALIZER
    };


    // Otwarcie pliku wejsciowego
    shared.input = fopen(argv[2], "r");

    if (shared.input == NULL)
        ERR("fopen input");


    // Otwarcie pliku wyjsciowego
    shared.output = fopen(argv[3], "w");

    if (shared.output == NULL)
        ERR("fopen output");


    // Alokacja argumentow workerow
    argsWorker_t *args = malloc(
        n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");


    // Tworzenie workerow
    for (int i = 0; i < n; i++)
    {
        args[i].id = i + 1;
        args[i].processedCount = 0;

        args[i].shared = &shared;

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }


    // Dolaczenie workerow
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(
            args[i].tid, NULL));
    }


    // Wypisanie statystyk
    int total = 0;

    for (int i = 0; i < n; i++)
    {
        printf("Worker %d przetworzyl %d liczb\n",
               args[i].id,
               args[i].processedCount);

        total += args[i].processedCount;
    }

    printf("Lacznie: %d liczb\n", total);


    // Sprawdzenie bledow odczytu
    if (ferror(shared.input))
        fprintf(stderr, "Input read error\n");


    // Zamkniecie plikow
    if (fclose(shared.input) == EOF)
        ERR("fclose input");

    if (fclose(shared.output) == EOF)
        ERR("fclose output");


    // Niszczenie mutexow
    HANDLE_ERR(pthread_mutex_destroy(
        &shared.mxInput));

    HANDLE_ERR(pthread_mutex_destroy(
        &shared.mxOutput));


    free(args);

    return EXIT_SUCCESS;
}
