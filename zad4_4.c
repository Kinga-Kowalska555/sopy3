#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>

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

#define MIN_N 8
#define MAX_N 256
#define MIN_M 1
#define MAX_M 16

#define WORK_TIME 100
#define SWAP_TIME 50
#define ALARM_TIME 1

typedef struct shared_state
{
    int n;
    int* products;
    pthread_mutex_t* product_mtx;

    int stop;
    pthread_mutex_t stop_mtx;
} shared_state;

typedef struct worker_args
{
    pthread_t tid;
    int id;
    unsigned int seed;
    shared_state* shared;

    int canceled;
} worker_args;

typedef struct signal_args
{
    shared_state* shared;
    sigset_t* mask;

    worker_args* workers;
    int m;
    int remaining;
    unsigned int seed;
} signal_args;

void usage(char* pname)
{
    fprintf(stderr, "Usage: %s [8 <= N <= 256] [1 <= M <= 16]\n",
            pname);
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

void shuffle(int* array, int n, unsigned int* seed)
{
    for (int i = n - 1; i > 0; i--)
    {
        int j = rand_r(seed) % (i + 1);

        int tmp = array[i];
        array[i] = array[j];
        array[j] = tmp;
    }
}

void print_products(shared_state* shared)
{
    printf("Products: [ ");

    for (int i = 0; i < shared->n; i++)
        printf("%d ", shared->products[i]);

    printf("]\n");
}

void lock_all(shared_state* shared)
{
    for (int i = 0; i < shared->n; i++)
        pthread_mutex_lock(&shared->product_mtx[i]);
}

void unlock_all(shared_state* shared)
{
    for (int i = shared->n - 1; i >= 0; i--)
        pthread_mutex_unlock(&shared->product_mtx[i]);
}

int should_stop(shared_state* shared)
{
    pthread_mutex_lock(&shared->stop_mtx);

    int stop = shared->stop;

    pthread_mutex_unlock(&shared->stop_mtx);

    return stop;
}

void stop_workers(shared_state* shared)
{
    pthread_mutex_lock(&shared->stop_mtx);

    shared->stop = 1;

    pthread_mutex_unlock(&shared->stop_mtx);
}

void sort_pair(shared_state* shared, int a, int b)
{
    int first = a < b ? a : b;
    int second = a < b ? b : a;

    int oldstate;

    HANDLE_ERR(pthread_setcancelstate(
        PTHREAD_CANCEL_DISABLE, &oldstate));

    pthread_mutex_lock(&shared->product_mtx[first]);
    pthread_mutex_lock(&shared->product_mtx[second]);

    if (shared->products[first] > shared->products[second])
    {
        msleep(SWAP_TIME);

        int tmp = shared->products[first];

        shared->products[first] = shared->products[second];
        shared->products[second] = tmp;
    }

    pthread_mutex_unlock(&shared->product_mtx[second]);
    pthread_mutex_unlock(&shared->product_mtx[first]);

    HANDLE_ERR(pthread_setcancelstate(oldstate, NULL));

    pthread_testcancel();
}

void* worker_thread(void* void_args)
{
    worker_args* args = void_args;
    shared_state* shared = args->shared;

    HANDLE_ERR(pthread_setcanceltype(
        PTHREAD_CANCEL_DEFERRED, NULL));

    printf("Worker %d: Reporting for the night shift!\n",
           args->id);

    while (!should_stop(shared))
    {
        int a = rand_r(&args->seed) % shared->n;
        int b;

        do
        {
            b = rand_r(&args->seed) % shared->n;
        } while (a == b);

        msleep(WORK_TIME);

        sort_pair(shared, a, b);
    }

    printf("Worker %d: Finishing the night shift!\n",
           args->id);

    return NULL;
}

void cancel_worker(signal_args* args)
{
    if (args->remaining == 0)
        return;

    int selected = rand_r(&args->seed) % args->remaining;

    for (int i = 0; i < args->m; i++)
    {
        if (args->workers[i].canceled)
            continue;

        if (selected == 0)
        {
            HANDLE_ERR(pthread_cancel(
                args->workers[i].tid));

            args->workers[i].canceled = 1;
            args->remaining--;

            printf("Worker %d: Cancellation requested!\n",
                   args->workers[i].id);

            return;
        }

        selected--;
    }
}

void* signal_thread(void* void_args)
{
    signal_args* args = void_args;
    shared_state* shared = args->shared;

    alarm(ALARM_TIME);

    while (args->remaining > 0)
    {
        int signo;

        HANDLE_ERR(sigwait(args->mask, &signo));

        switch (signo)
        {
            case SIGINT:
                stop_workers(shared);

                alarm(0);

                return NULL;

            case SIGALRM:
                lock_all(shared);

                print_products(shared);

                unlock_all(shared);

                alarm(ALARM_TIME);

                break;

            case SIGUSR1:
                lock_all(shared);

                shuffle(shared->products,
                        shared->n, &args->seed);

                unlock_all(shared);

                printf("Products shuffled!\n");

                break;

            case SIGUSR2:
                cancel_worker(args);

                break;
        }
    }

    stop_workers(shared);
    alarm(0);

    return NULL;
}

int main(int argc, char** argv)
{
    if (argc != 3)
        usage(argv[0]);

    int n = atoi(argv[1]);
    int m = atoi(argv[2]);

    if (n < MIN_N || n > MAX_N ||
        m < MIN_M || m > MAX_M)
        usage(argv[0]);

    sigset_t mask;

    if (sigemptyset(&mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&mask, SIGINT) == -1)
        ERR("sigaddset");

    if (sigaddset(&mask, SIGALRM) == -1)
        ERR("sigaddset");

    if (sigaddset(&mask, SIGUSR1) == -1)
        ERR("sigaddset");

    if (sigaddset(&mask, SIGUSR2) == -1)
        ERR("sigaddset");

    HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

    shared_state shared = {
        .n = n,
        .stop = 0,
        .stop_mtx = PTHREAD_MUTEX_INITIALIZER
    };

    shared.products = malloc(n * sizeof(int));

    if (shared.products == NULL)
        ERR("malloc");

    shared.product_mtx = malloc(n * sizeof(pthread_mutex_t));

    if (shared.product_mtx == NULL)
        ERR("malloc");

    for (int i = 0; i < n; i++)
    {
        shared.products[i] = i + 1;

        HANDLE_ERR(pthread_mutex_init(
            &shared.product_mtx[i], NULL));
    }

    unsigned int seed = time(NULL);

    shuffle(shared.products, n, &seed);

    print_products(&shared);

    worker_args* workers = malloc(m * sizeof(worker_args));

    if (workers == NULL)
        ERR("malloc");

    for (int i = 0; i < m; i++)
    {
        workers[i].id = i + 1;
        workers[i].seed = rand_r(&seed);
        workers[i].shared = &shared;
        workers[i].canceled = 0;

        HANDLE_ERR(pthread_create(&workers[i].tid, NULL,
                                  worker_thread, &workers[i]));
    }

    signal_args sig_args = {
        .shared = &shared,
        .mask = &mask,
        .workers = workers,
        .m = m,
        .remaining = m,
        .seed = rand_r(&seed)
    };

    pthread_t signal_tid;

    HANDLE_ERR(pthread_create(&signal_tid, NULL,
                              signal_thread, &sig_args));

    printf("PID: %ld\n", (long)getpid());

    HANDLE_ERR(pthread_join(signal_tid, NULL));

    for (int i = 0; i < m; i++)
    {
        void* result;

        HANDLE_ERR(pthread_join(workers[i].tid, &result));

        if (result == PTHREAD_CANCELED)
            printf("Worker %d was canceled.\n", workers[i].id);
    }

    print_products(&shared);

    for (int i = 0; i < n; i++)
        HANDLE_ERR(pthread_mutex_destroy(
            &shared.product_mtx[i]));

    HANDLE_ERR(pthread_mutex_destroy(&shared.stop_mtx));

    free(shared.product_mtx);
    free(shared.products);
    free(workers);

    printf("Shop closed!\n");

    return EXIT_SUCCESS;
}
