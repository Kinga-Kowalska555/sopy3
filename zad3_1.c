#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

typedef struct dog_args
{
    pthread_t tid;
    int id;
    int n;
    int* track;
    unsigned int seed;
} dog_args;

void usage(char* pname)
{
    fprintf(stderr, "Usage: %s [n > 20] [m > 2]\n", pname);
    exit(EXIT_FAILURE);
}

void print_track(int* track, int n)
{
    for (int i = 0; i < n; i++)
        printf("%d ", track[i]);

    printf("\n");
}

void* dog_thread(void* void_args)
{
    dog_args* args = void_args;

    int position = rand_r(&args->seed) % args->n;

    args->track[position]++;

    printf("Dog %d, position %d\n", args->id, position);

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

    int* track = calloc(n, sizeof(int));

    if (track == NULL)
        ERR("calloc");

    dog_args* dogs = malloc(m * sizeof(dog_args));

    if (dogs == NULL)
        ERR("malloc");

    srand(time(NULL));

    for (int i = 0; i < m; i++)
    {
        dogs[i].id = i + 1;
        dogs[i].n = n;
        dogs[i].track = track;
        dogs[i].seed = rand();

        HANDLE_ERR(pthread_create(&dogs[i].tid, NULL,
                                  dog_thread, &dogs[i]));
    }

    for (int i = 0; i < m; i++)
        HANDLE_ERR(pthread_join(dogs[i].tid, NULL));

    print_track(track, n);

    free(dogs);
    free(track);

    return EXIT_SUCCESS;
}
