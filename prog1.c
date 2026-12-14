#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))
#define HANDLE_ERR(func)                                                             \
    ({                                                                               \
        int __result = func;                                                         \
        if (__result)                                                                \
        {                                                                            \
            fprintf(stderr, #func);                                                  \
            fprintf(stderr, ": %s %s:%d\n", strerror(__result), __FILE__, __LINE__); \
            exit(EXIT_FAILURE);                                                      \
        }                                                                            \
    })

typedef struct targs
{
    pthread_t tid;
    unsigned int seed;
    int samples_count;
    int result;
} targs_t;

void* pi_estimation(void* args);

void usage(char* pname)
{
    fprintf(stderr, "Usage: %s [num_threads > 0] [num_samples > 0]\n", pname);
    exit(EXIT_FAILURE);
}

void create_threads(int thread_count, int samples_count,
                    targs_t *estimations)
{
    srand(time(NULL));

    for (int i = 0; i < thread_count; i++)
    {
        estimations[i].seed = rand();
        estimations[i].samples_count = samples_count;

        HANDLE_ERR(pthread_create(
            &estimations[i].tid, NULL,
            pi_estimation, &estimations[i]
        ));
    }
}

int main(int argc, char** argv)
{
    if (argc != 3)
        usage(argv[0]);

    int thread_count = atoi(argv[1]);
    int samples_count = atoi(argv[2]);

    if (thread_count <= 0 || samples_count <= 0)
        usage(argv[0]);

    targs_t *estimations = malloc(sizeof(targs_t) * thread_count);

    if (estimations == NULL)
        ERR("malloc");

    create_threads(thread_count, samples_count, estimations);

    double cumulative_result = 0;

    for (int i = 0; i < thread_count; i++)
    {
        HANDLE_ERR(pthread_join(estimations[i].tid, NULL));
  
        cumulative_result += estimations[i].result;
    }
  
    const double sum_avg = cumulative_result / (double)thread_count;
    const double pi_estimate = (2.0 * (double)samples_count) / (sum_avg * sum_avg);
    printf("Estimated value of PI is %f\n", pi_estimate);

    free(estimations);
}



void *pi_estimation(void *void_ptr)
{
    targs_t *args = void_ptr;

    int inner_count = 0;

    for (int i = 0; i < args->samples_count; i++)
    {
        inner_count += (rand_r(&args->seed) % 2) ? 1 : -1;
    }

    args->result = abs(inner_count);

    return NULL;
}

// do wersji labowej 

int cumulative_result = 0;

for (int i = 0; i < thread_count; i++)
{
    void *returned = NULL;

    HANDLE_ERR(pthread_join(estimations[i].tid, &returned));

    int *subresult = returned;

    if (subresult != NULL)
    {
        cumulative_result += *subresult;
        free(subresult);
    }
}


