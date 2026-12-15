#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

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

    pthread_mutex_t* track_mtx;
    pthread_mutex_t finished_mtx;
} shared_state;

typedef struct dog_args
{
    pthread_t tid;
    int id;
    unsigned int seed;
    shared_state* shared;
} dog_args;

typedef struct cleanup_args
{
    shared_state* shared;
    int* position;
} cleanup_args;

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
    {
        pthread_mutex_lock(&shared->track_mtx[i]);
        int value = shared->track[i];
        pthread_mutex_unlock(&shared->track_mtx[i]);

        printf("%d ", value);
    }

    printf("]\n");
}

int move_dog(shared_state* shared, int position, int next)
{
    if (position == next)
        return 0;

    int first = position < next ? position : next;
    int second = position < next ? next : position;

    pthread_mutex_lock(&shared->track_mtx[first]);
    pthread_mutex_lock(&shared->track_mtx[second]);

    if (shared->track[next] > 0)
    {
        pthread_mutex_unlock(&shared->track_mtx[second]);
        pthread_mutex_unlock(&shared->track_mtx[first]);
        return 0;
    }

    shared->track[position]--;
    shared->track[next]++;

    pthread_mutex_unlock(&shared->track_mtx[second]);
    pthread_mutex_unlock(&shared->track_mtx[first]);

    return 1;
}

void remove_dog(void* void_args)
{
    cleanup_args* args = void_args;

    int position = *args->position;
    shared_state* shared = args->shared;

    pthread_mutex_lock(&shared->track_mtx[position]);
    shared->track[position]--;
    pthread_mutex_unlock(&shared->track_mtx[position]);
}

void* dog_thread(void* void_args)
{
    dog_args* args = void_args;
    shared_state* shared = args->shared;

    HANDLE_ERR(pthread_setcanceltype(
        PTHREAD_CANCEL_DEFERRED, NULL));

    int position = 0;
    int direction = 1;

    pthread_mutex_lock(&shared->track_mtx[position]);
    shared->track[position]++;
    pthread_mutex_unlock(&shared->track_mtx[position]);

    cleanup_args cleanup = {
        .shared = shared,
        .position = &position
    };

    pthread_cleanup_push(remove_dog, &cleanup);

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

        if (!move_dog(shared, position, next))
        {
            printf("Dog %d: waf waf waf\n", args->id);
            continue;
        }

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
            HANDLE_ERR(pthread_setcancelstate(
                PTHREAD_CANCEL_DISABLE, NULL));

            pthread_mutex_lock(&shared->finished_mtx);

            int place = shared->finished++;

            if (place < PODIUM_SIZE)
                shared->podium[place] = args->id;

            pthread_mutex_unlock(&shared->finished_mtx);

            printf("Dog %d finished in place %d\n",
                   args->id, place + 1);

            break;
        }
    }

    pthread_cleanup_pop(1);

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

    sigset_t mask;

    if (sigemptyset(&mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&mask, SIGINT) == -1)
        ERR("sigaddset");

    HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

    shared_state shared = {
        .n = n,
        .finished = 0,
        .podium = {0},
        .finished_mtx = PTHREAD_MUTEX_INITIALIZER
    };

    shared.track = calloc(n, sizeof(int));

    if (shared.track == NULL)
        ERR("calloc");

    shared.track_mtx = malloc(n * sizeof(pthread_mutex_t));

    if (shared.track_mtx == NULL)
        ERR("malloc");

    for (int i = 0; i < n; i++)
        HANDLE_ERR(pthread_mutex_init(&shared.track_mtx[i], NULL));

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

    int interrupted = 0;

    while (1)
    {
        pthread_mutex_lock(&shared.finished_mtx);
        int finished = shared.finished;
        pthread_mutex_unlock(&shared.finished_mtx);

        if (finished == m)
            break;

        struct timespec timeout = {1, 0};

        int signo = sigtimedwait(&mask, NULL, &timeout);

        if (signo == SIGINT)
        {
            interrupted = 1;
            break;
        }

        if (signo == -1 && errno == EAGAIN)
        {
            print_track(&shared);
        }
        else if (signo == -1 && errno != EINTR)
        {
            ERR("sigtimedwait");
        }
    }

    if (interrupted)
    {
        for (int i = 0; i < m; i++)
            HANDLE_ERR(pthread_cancel(dogs[i].tid));
    }

    for (int i = 0; i < m; i++)
        HANDLE_ERR(pthread_join(dogs[i].tid, NULL));

    if (interrupted)
    {
        printf("Race interrupted!\n");
    }
    else
    {
        printf("Podium:\n");

        for (int i = 0; i < PODIUM_SIZE; i++)
            printf("Place %d: Dog %d\n",
                   i + 1, shared.podium[i]);
    }

    for (int i = 0; i < n; i++)
        HANDLE_ERR(pthread_mutex_destroy(&shared.track_mtx[i]));

    HANDLE_ERR(pthread_mutex_destroy(&shared.finished_mtx));

    free(shared.track_mtx);
    free(dogs);
    free(shared.track);

    return EXIT_SUCCESS;
}
