void* displaying_thread(void* void_args)
{
    thread_args* args = void_args;

    struct timespec last_frame = {0, 0};
    struct timespec now;

    while (1)
    {
        video_frame* frame = pop(args->transformed);

        if (clock_gettime(CLOCK_MONOTONIC, &now))
            ERR("clock_gettime");

        long elapsed = ELAPSED(last_frame, now);

        if (elapsed < FRAME_INTERVAL)
        {
            long remaining = FRAME_INTERVAL - elapsed;

            struct timespec ts = {
                0,
                remaining
            };

            if (TEMP_FAILURE_RETRY(nanosleep(&ts, &ts)) < 0)
                ERR("nanosleep");
        }

        if (clock_gettime(CLOCK_MONOTONIC, &last_frame))
            ERR("clock_gettime");

        display_frame(frame);
    }

    return NULL;
}
