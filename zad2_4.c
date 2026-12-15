#include "video-player.h"
#include <pthread.h>

#define HANDLE_ERR(func)                                  \
    do {                                                  \
        int result = (func);                              \
        if (result != 0) {                                \
            fprintf(stderr, "%s: %s\n", #func,            \
                    strerror(result));                    \
            exit(EXIT_FAILURE);                           \
        }                                                 \
    } while (0)

#define WAIT_MS 5
#define FPS 30
#define FRAME_INTERVAL ((1000000000L + FPS - 1) / FPS)

typedef struct circular_buffer
{
    video_frame* frames[BUFFER_SIZE];
    int head;
    int tail;
    int count;
    int stop;
    pthread_mutex_t mutex;
} circular_buffer;

typedef struct thread_args
{
    circular_buffer* decoded;
    circular_buffer* transformed;
} thread_args;

void msleep(int ms)
{
    struct timespec ts = {
        ms / 1000,
        (ms % 1000) * 1000000L
    };

    if (TEMP_FAILURE_RETRY(nanosleep(&ts, &ts)) < 0)
        ERR("nanosleep");
}

circular_buffer* circular_buffer_create()
{
    circular_buffer* buffer = malloc(sizeof(circular_buffer));

    if (buffer == NULL)
        ERR("malloc");

    buffer->head = 0;
    buffer->tail = 0;
    buffer->count = 0;
    buffer->stop = 0;

    for (int i = 0; i < BUFFER_SIZE; i++)
        buffer->frames[i] = NULL;

    HANDLE_ERR(pthread_mutex_init(&buffer->mutex, NULL));

    return buffer;
}

int circular_buffer_push(circular_buffer* buffer,
                         video_frame* frame)
{
    while (1)
    {
        pthread_mutex_lock(&buffer->mutex);

        if (buffer->stop)
        {
            pthread_mutex_unlock(&buffer->mutex);
            return 0;
        }

        if (buffer->count < BUFFER_SIZE)
        {
            buffer->frames[buffer->head] = frame;
            buffer->head = (buffer->head + 1) % BUFFER_SIZE;
            buffer->count++;

            pthread_mutex_unlock(&buffer->mutex);
            return 1;
        }

        pthread_mutex_unlock(&buffer->mutex);
        msleep(WAIT_MS);
    }
}

video_frame* circular_buffer_pop(circular_buffer* buffer)
{
    while (1)
    {
        pthread_mutex_lock(&buffer->mutex);

        if (buffer->stop)
        {
            pthread_mutex_unlock(&buffer->mutex);
            return NULL;
        }

        if (buffer->count > 0)
        {
            video_frame* frame = buffer->frames[buffer->tail];
            buffer->frames[buffer->tail] = NULL;

            buffer->tail = (buffer->tail + 1) % BUFFER_SIZE;
            buffer->count--;

            pthread_mutex_unlock(&buffer->mutex);
            return frame;
        }

        pthread_mutex_unlock(&buffer->mutex);
        msleep(WAIT_MS);
    }
}

void circular_buffer_stop(circular_buffer* buffer)
{
    pthread_mutex_lock(&buffer->mutex);
    buffer->stop = 1;
    pthread_mutex_unlock(&buffer->mutex);
}

void circular_buffer_destroy(circular_buffer* buffer)
{
    for (int i = 0; i < BUFFER_SIZE; i++)
        free(buffer->frames[i]);

    HANDLE_ERR(pthread_mutex_destroy(&buffer->mutex));

    free(buffer);
}

void* decoding_thread(void* void_args)
{
    thread_args* args = void_args;

    while (1)
    {
        video_frame* frame = decode_frame();

        if (!circular_buffer_push(args->decoded, frame))
        {
            free(frame);
            break;
        }
    }

    return NULL;
}

void* transforming_thread(void* void_args)
{
    thread_args* args = void_args;

    while (1)
    {
        video_frame* frame = circular_buffer_pop(args->decoded);

        if (frame == NULL)
            break;

        transform_frame(frame);

        if (!circular_buffer_push(args->transformed, frame))
        {
            free(frame);
            break;
        }
    }

    return NULL;
}

void* displaying_thread(void* void_args)
{
    thread_args* args = void_args;

    struct timespec last_frame = {0, 0};
    struct timespec now;

    while (1)
    {
        video_frame* frame =
            circular_buffer_pop(args->transformed);

        if (frame == NULL)
            break;

        if (clock_gettime(CLOCK_MONOTONIC, &now))
            ERR("clock_gettime");

        long elapsed = ELAPSED(last_frame, now);

        if (elapsed < FRAME_INTERVAL)
        {
            long remaining = FRAME_INTERVAL - elapsed;

            struct timespec ts = {0, remaining};

            if (TEMP_FAILURE_RETRY(nanosleep(&ts, &ts)) < 0)
                ERR("nanosleep");
        }

        if (clock_gettime(CLOCK_MONOTONIC, &last_frame))
            ERR("clock_gettime");

        display_frame(frame);
    }

    return NULL;
}

int main(int argc, char* argv[])
{
    UNUSED(argc);
    UNUSED(argv);

    sigset_t mask;

    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);

    HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

    circular_buffer* decoded = circular_buffer_create();
    circular_buffer* transformed = circular_buffer_create();

    thread_args args = {
        .decoded = decoded,
        .transformed = transformed
    };

    pthread_t decoder;
    pthread_t transformer;
    pthread_t displayer;

    HANDLE_ERR(pthread_create(&decoder, NULL,
                              decoding_thread, &args));

    HANDLE_ERR(pthread_create(&transformer, NULL,
                              transforming_thread, &args));

    HANDLE_ERR(pthread_create(&displayer, NULL,
                              displaying_thread, &args));

    int signo;
    HANDLE_ERR(sigwait(&mask, &signo));

    circular_buffer_stop(decoded);
    circular_buffer_stop(transformed);

    HANDLE_ERR(pthread_join(decoder, NULL));
    HANDLE_ERR(pthread_join(transformer, NULL));
    HANDLE_ERR(pthread_join(displayer, NULL));

    circular_buffer_destroy(decoded);
    circular_buffer_destroy(transformed);

    printf("Program finished successfully.\n");

    exit(EXIT_SUCCESS);
}
