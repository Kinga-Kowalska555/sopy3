
#include <pthread.h>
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


// Dane wspoldzielone
typedef struct sharedData
{
    int rows;
    int cols;

    int **seats;
    pthread_mutex_t **mx;

} sharedData_t;


// Indywidualne dane workera
typedef struct argsWorker
{
    pthread_t tid;
    unsigned int seed;
    int id;

    sharedData_t *shared;

} argsWorker_t;


void *worker(void *voidArgs)
{
    argsWorker_t *args = voidArgs;

    for (int i = 0; i < 10; i++)
    {
        // Losowanie wspolrzednych miejsca
        int r = rand_r(&args->seed)
                % args->shared->rows;

        int c = rand_r(&args->seed)
                % args->shared->cols;

        // Zablokowanie konkretnego miejsca
        HANDLE_ERR(pthread_mutex_lock(
            &args->shared->mx[r][c]));

        // Sprawdzenie, czy miejsce jest wolne
        if (args->shared->seats[r][c] == 0)
        {
            args->shared->seats[r][c] = args->id;

            HANDLE_ERR(pthread_mutex_unlock(
                &args->shared->mx[r][c]));

            printf("Klient %d zarezerwowal [%d][%d]\n",
                   args->id, r, c);

            return NULL;
        }

        // Miejsce bylo zajete
        HANDLE_ERR(pthread_mutex_unlock(
            &args->shared->mx[r][c]));
    }

    printf("Klient %d nie znalazl miejsca\n",
           args->id);

    return NULL;
}


int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "Usage: %s n r c\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int n = atoi(argv[1]);
    int rows = atoi(argv[2]);
    int cols = atoi(argv[3]);

    if (n <= 0 || rows <= 0 || cols <= 0)
        exit(EXIT_FAILURE);

    srand(time(NULL));

    // Inicjalizacja danych wspoldzielonych
    sharedData_t shared = {
        .rows = rows,
        .cols = cols
    };


    // Alokacja tablicy wskaznikow na miejsca
    shared.seats = malloc(rows * sizeof(int *));

    if (shared.seats == NULL)
        ERR("malloc");


    // Alokacja tablicy wskaznikow na mutexy
    shared.mx = malloc(
        rows * sizeof(pthread_mutex_t *));

    if (shared.mx == NULL)
        ERR("malloc");


    // Alokacja poszczegolnych rzedow
    for (int i = 0; i < rows; i++)
    {
        shared.seats[i] = calloc(cols, sizeof(int));

        if (shared.seats[i] == NULL)
            ERR("calloc");

        shared.mx[i] = malloc(
            cols * sizeof(pthread_mutex_t));

        if (shared.mx[i] == NULL)
            ERR("malloc");

        // Inicjalizacja mutexow w rzedzie
        for (int j = 0; j < cols; j++)
        {
            HANDLE_ERR(pthread_mutex_init(
                &shared.mx[i][j], NULL));
        }
    }


    // Alokacja indywidualnych argumentow
    argsWorker_t *args = malloc(
        n * sizeof(argsWorker_t));

    if (args == NULL)
        ERR("malloc");


    // Tworzenie workerow
    for (int i = 0; i < n; i++)
    {
        args[i].id = i + 1;
        args[i].seed = rand();
        args[i].shared = &shared;

        HANDLE_ERR(pthread_create(
            &args[i].tid, NULL, worker, &args[i]));
    }


    // Oczekiwanie na workerow
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(args[i].tid, NULL));
    }


    // Wypisanie koncowego stanu sali
    printf("\nKoncowy stan sali:\n\n");

    for (int i = 0; i < rows; i++)
    {
        for (int j = 0; j < cols; j++)
        {
            printf("%4d", shared.seats[i][j]);
        }

        printf("\n");
    }


    // Niszczenie mutexow i zwalnianie rzedow
    for (int i = 0; i < rows; i++)
    {
        for (int j = 0; j < cols; j++)
        {
            HANDLE_ERR(pthread_mutex_destroy(
                &shared.mx[i][j]));
        }

        free(shared.mx[i]);
        free(shared.seats[i]);
    }


    // Zwalnianie tablic wskaznikow
    free(shared.mx);
    free(shared.seats);

    free(args);

    return EXIT_SUCCESS;
}
