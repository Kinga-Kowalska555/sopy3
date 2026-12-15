
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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


void *worker(void *arg)
{
    printf("*");

    return NULL;
}


int main(int argc, char **argv)
{
    // Odczyt argumentu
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

    // Alokacja tablicy identyfikatorow
    pthread_t *threads = malloc(n * sizeof(pthread_t));

    if (threads == NULL)
        ERR("malloc");

    // Tworzenie watkow
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_create(
            &threads[i], NULL, worker, NULL));
    }

    // Oczekiwanie na wszystkie watki
    for (int i = 0; i < n; i++)
    {
        HANDLE_ERR(pthread_join(threads[i], NULL));
    }

    printf("\n");

    free(threads);

    return EXIT_SUCCESS;
}
