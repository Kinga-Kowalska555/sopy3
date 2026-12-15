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

typedef struct shared_frame
{
    video_frame* frame;
    pthread_mutex_t mutex;
} shared_frame;

typedef struct thread_args
{
    shared_frame* decoded;
    shared_frame* transformed;
} thread_args;

void msleep(int ms)
{
    struct timespec ts = {
        ms / 1000,
        (ms % 1000) * 1000000L
    };

    TEMP_FAILURE_RETRY(nanosleep(&ts, &ts));
}

void push(shared_frame* slot, video_frame* frame)
{
    while (1)
    {
        pthread_mutex_lock(&slot->mutex);

        if (slot->frame == NULL)
        {
            slot->frame = frame;
            pthread_mutex_unlock(&slot->mutex);
            return;
        }

        pthread_mutex_unlock(&slot->mutex);
        msleep(WAIT_MS);
    }
}

video_frame* pop(shared_frame* slot)
{
    while (1)
    {
        pthread_mutex_lock(&slot->mutex);

        if (slot->frame != NULL)
        {
            video_frame* frame = slot->frame;
            slot->frame = NULL;
            pthread_mutex_unlock(&slot->mutex);
            return frame;
        }

        pthread_mutex_unlock(&slot->mutex);
        msleep(WAIT_MS);
    }
}

void* decoding_thread(void* void_args)
{
    thread_args* args = void_args;

    while (1)
    {
        video_frame* frame = decode_frame();
        push(args->decoded, frame);
    }

    return NULL;
}

void* transforming_thread(void* void_args)
{
    thread_args* args = void_args;

    while (1)
    {
        video_frame* frame = pop(args->decoded);
        transform_frame(frame);
        push(args->transformed, frame);
    }

    return NULL;
}

void* displaying_thread(void* void_args)
{
    thread_args* args = void_args;

    while (1)
    {
        video_frame* frame = pop(args->transformed);
        display_frame(frame);
    }

    return NULL;
}

int main(int argc, char* argv[])
{
    UNUSED(argc);
    UNUSED(argv);

    shared_frame decoded = {
        .frame = NULL,
        .mutex = PTHREAD_MUTEX_INITIALIZER
    };

    shared_frame transformed = {
        .frame = NULL,
        .mutex = PTHREAD_MUTEX_INITIALIZER
    };

    thread_args args = {
        .decoded = &decoded,
        .transformed = &transformed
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

    HANDLE_ERR(pthread_join(decoder, NULL));
    HANDLE_ERR(pthread_join(transformer, NULL));
    HANDLE_ERR(pthread_join(displayer, NULL));

    pthread_mutex_destroy(&decoded.mutex);
    pthread_mutex_destroy(&transformed.mutex);

    exit(EXIT_SUCCESS);
}
