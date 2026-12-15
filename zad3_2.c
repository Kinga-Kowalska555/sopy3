#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>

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

#define MIN_SLEEP 200
#define MAX_SLEEP 1520
#define MAX_STEP 5
#define PODIUM_SIZE 3

typedef struct shared_state
{
    int* track;
    int n;
    int finished;
    int podium[PODIUM_SIZE];
} shared_state;

typedef struct dog_args
{
    pthread_t tid;
    int id;
    unsigned int seed;
    shared_state* shared;
} dog_args;

void usage(char* pname)
{
    fprintf(stderr, "Usage: %s [n > 20] [m > 2]\n", pname);
    exit(EXIT_FAILURE);
}

void msleep(int ms)
{
    struct timespec ts = {
        ms / 1000,
        (ms % 1000) * 1000000L
    };

    while (nanosleep(&ts, &ts) == -1)
    {
        if (errno != EINTR)
            ERR("nanosleep");
    }
}

void print_track(shared_state* shared)
{
    printf("Track: [ ");

    for (int i = 0; i < shared->n; i++)
        printf("%d ", shared->track[i]);

    printf("]\n");
}

void* dog_thread(void* void_args)
{
    dog_args* args = void_args;
    shared_state* shared = args->shared;

    int position = 0;
    int direction = 1;

    shared->track[position]++;

    while (1)
    {
        int delay = MIN_SLEEP +
            rand_r(&args->seed) % (MAX_SLEEP - MIN_SLEEP + 1);

        msleep(delay);

        int step = 1 + rand_r(&args->seed) % MAX_STEP;

        int next = position + direction * step;

        if (next >= shared->n)
            next = shared->n - 1;

        if (next < 0)
            next = 0;

        if (shared->track[next] > 0)
        {
            printf("Dog %d: waf waf waf\n", args->id);
            continue;
        }

        shared->track[position]--;
        shared->track[next]++;

        position = next;

        printf("Dog %d, position %d\n",
               args->id, position);

        if (position == shared->n - 1)
        {
            direction = -1;
            printf("Dog %d reached the end of the track\n",
                   args->id);
        }

        if (position == 0 && direction == -1)
        {
            int place = shared->finished++;

            if (place < PODIUM_SIZE)
                shared->podium[place] = args->id;

            printf("Dog %d finished in place %d\n",
                   args->id, place + 1);

            shared->track[position]--;

            return NULL;
        }
    }

    return NULL;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        usage(argv[0]);

    int n = atoi(argv[1]);
    int m = atoi(argv[2]);

    if (n <= 20 || m <= 2)
        usage(argv[0]);

    shared_state shared = {
        .n = n,
        .finished = 0,
        .podium = {0}
    };

    shared.track = calloc(n, sizeof(int));

    if (shared.track == NULL)
        ERR("calloc");

    dog_args* dogs = malloc(m * sizeof(dog_args));

    if (dogs == NULL)
        ERR("malloc");

    srand(time(NULL));

    for (int i = 0; i < m; i++)
    {
        dogs[i].id = i + 1;
        dogs[i].shared = &shared;
        dogs[i].seed = rand();

        HANDLE_ERR(pthread_create(&dogs[i].tid, NULL,
                                  dog_thread, &dogs[i]));
    }

    while (shared.finished < m)
    {
        msleep(1000);
        print_track(&shared);
    }

    for (int i = 0; i < m; i++)
        HANDLE_ERR(pthread_join(dogs[i].tid, NULL));

    printf("Podium:\n");

    for (int i = 0; i < PODIUM_SIZE; i++)
        printf("Place %d: Dog %d\n",
               i + 1, shared.podium[i]);

    free(dogs);
    free(shared.track);

    return EXIT_SUCCESS;
}
