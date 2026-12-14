#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BIN_COUNT 11

#define NEXT_DOUBLE(seedptr) \
    ((double)rand_r(seedptr) / (double)RAND_MAX)

#define ERR(source) \
    (perror(source), fprintf(stderr, "%s:%d\n", \
    __FILE__, __LINE__), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                                      \
    ({                                                        \
        int __result = func;                                  \
        if (__result)                                         \
        {                                                     \
            fprintf(stderr, #func);                           \
            fprintf(stderr, ": %s %s:%d\n",                   \
                    strerror(__result), __FILE__, __LINE__);  \
            exit(EXIT_FAILURE);                               \
        }                                                     \
    })

typedef struct shared_state
{
    int balls_waiting;
    int bins[BIN_COUNT];
    int balls_thrown;

    pthread_mutex_t bins_mtx[BIN_COUNT];
    pthread_mutex_t balls_waiting_mtx;
    pthread_mutex_t balls_thrown_mtx;

} shared_state_t;


typedef struct thrower_args
{
    pthread_t tid;
    unsigned int seed;
    shared_state_t *shared;

} thrower_args_t;


void *throwing_func(void *args);


void usage(char *pname)
{
    fprintf(stderr,
        "Usage: %s [num_balls>0] [num_throwers>0]\n",
        pname);

    exit(EXIT_FAILURE);
}


int main(int argc, char **argv)
{
    // 1. Pobranie argumentow

    if (argc != 3)
        usage(argv[0]);

    int balls_count = atoi(argv[1]);
    int throwers_count = atoi(argv[2]);

    if (balls_count <= 0 || throwers_count <= 0)
        usage(argv[0]);


    // 2. Inicjalizacja wspolnej struktury

    shared_state_t shared = {
        .balls_waiting = balls_count,
        .balls_thrown = 0,
        .balls_waiting_mtx = PTHREAD_MUTEX_INITIALIZER,
        .balls_thrown_mtx = PTHREAD_MUTEX_INITIALIZER,
        .bins = {0}
    };

    for (int i = 0; i < BIN_COUNT; i++)
    {
        HANDLE_ERR(pthread_mutex_init(
            &shared.bins_mtx[i], NULL));
    }

    int balls_thrown = shared.balls_thrown;


    // 3. Alokacja tablicy argumentow watkow

    thrower_args_t *args =
        malloc(sizeof(thrower_args_t) * throwers_count);

    if (args == NULL)
        ERR("malloc");


    // 4. Przygotowanie atrybutow detached

    pthread_attr_t attr;

    HANDLE_ERR(pthread_attr_init(&attr));

    HANDLE_ERR(pthread_attr_setdetachstate(
        &attr, PTHREAD_CREATE_DETACHED));


    // 5. Tworzenie watkow

    srand(time(NULL));

    for (int i = 0; i < throwers_count; i++)
    {
        args[i].seed = rand();
        args[i].shared = &shared;

        HANDLE_ERR(pthread_create(
            &args[i].tid,
            &attr,
            throwing_func,
            &args[i]
        ));
    }

    pthread_attr_destroy(&attr);


    // 6. Oczekiwanie na zakonczenie symulacji

    while (balls_thrown < balls_count)
    {
        sleep(1);

        pthread_mutex_lock(&shared.balls_thrown_mtx);

        balls_thrown = shared.balls_thrown;

        pthread_mutex_unlock(&shared.balls_thrown_mtx);
    }


    // 7. Obliczanie wynikow

    int final_balls_count = 0;
    double mean_val = 0.0;

    for (int i = 0; i < BIN_COUNT; i++)
    {
        final_balls_count += shared.bins[i];

        mean_val += (double)shared.bins[i] * i;
    }

    mean_val = mean_val / final_balls_count;


    // 8. Wypisywanie wynikow

    printf("Bins count:\n");

    for (int i = 0; i < BIN_COUNT; i++)
    {
        printf("%d\t", shared.bins[i]);
    }

    printf("\nTotal balls count: %d\nMean value: %f\n",
           final_balls_count, mean_val);


    // Nie zwalniamy args ani wszystkich mutexow,
    // poniewaz workery moga jeszcze z nich korzystac.

    exit(EXIT_SUCCESS);
}


void *throwing_func(void *void_args)
{
    thrower_args_t *args = void_args;

    while (1)
    {
        // 1. Pobranie kulki ze wspolnej puli

        pthread_mutex_lock(&args->shared->balls_waiting_mtx);

        if (args->shared->balls_waiting > 0)
        {
            args->shared->balls_waiting--;

            pthread_mutex_unlock(
                &args->shared->balls_waiting_mtx);
        }
        else
        {
            pthread_mutex_unlock(
                &args->shared->balls_waiting_mtx);

            break;
        }


        // 2. Losowanie drogi kulki

        int binno = 0;

        for (int i = 0; i < BIN_COUNT - 1; i++)
        {
            if (NEXT_DOUBLE(&args->seed) > 0.5)
            {
                binno++;
            }
        }


        // 3. Aktualizacja odpowiedniego pojemnika

        pthread_mutex_lock(&args->shared->bins_mtx[binno]);

        args->shared->bins[binno]++;

        pthread_mutex_unlock(&args->shared->bins_mtx[binno]);


        // 4. Aktualizacja licznika zrzuconych kulek

        pthread_mutex_lock(&args->shared->balls_thrown_mtx);

        args->shared->balls_thrown++;

        pthread_mutex_unlock(&args->shared->balls_thrown_mtx);
    }

    return NULL;
}
