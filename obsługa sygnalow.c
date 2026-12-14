sigset_t mask;

sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

// Tworzenie watkow

void *signal_worker(void *arg)
{
    sigset_t *mask = arg;

    int sig;

    while (1)
    {
        HANDLE_ERR(sigwait(mask, &sig));

        switch (sig)
        {
            case SIGUSR1:
                // Obsluga SIGUSR1
                break;

            case SIGINT:
                // Obsluga SIGINT
                return NULL;
        }
    }

    return NULL;
}
