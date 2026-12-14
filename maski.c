#include <signal.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>


// ===== OPERACJE NA ZBIORZE SYGNALOW =====

sigset_t mask;

// Utworzenie pustego zbioru
sigemptyset(&mask);

// Wypelnienie zbioru wszystkimi sygnalami
sigfillset(&mask);

// Dodanie sygnalu do zbioru
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGINT);

// Usuniecie sygnalu ze zbioru
sigdelset(&mask, SIGUSR1);

// Sprawdzenie, czy sygnal nalezy do zbioru
// 1 - nalezy, 0 - nie nalezy, -1 - blad
if (sigismember(&mask, SIGINT) == 1)
{
    printf("SIGINT nalezy do zbioru\n");
}


// ===== OPERACJE NA RZECZYWISTEJ MASCE WATKU =====

// Dodanie sygnalow do aktualnej maski (zablokowanie)
sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));


// Usuniecie sygnalow z aktualnej maski (odblokowanie)
sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_UNBLOCK, &mask, NULL));


// Zastapienie calej aktualnej maski nowa maska
sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_SETMASK, &mask, NULL));


// ===== ODCZYTYWANIE I ZAPAMIETYWANIE MASKI =====

// Odczyt aktualnej maski bez jej modyfikowania
sigset_t currentmask;

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, NULL, &currentmask));


// Sprawdzenie, czy aktualny watek blokuje SIGUSR1
HANDLE_ERR(pthread_sigmask(SIG_BLOCK, NULL, &currentmask));

if (sigismember(&currentmask, SIGUSR1) == 1)
{
    printf("SIGUSR1 jest zablokowany\n");
}
else
{
    printf("SIGUSR1 nie jest zablokowany\n");
}


// Zablokowanie sygnalu i zapamietanie poprzedniej maski
sigset_t oldmask;

sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, &oldmask));


// Przywrocenie poprzedniej maski
HANDLE_ERR(pthread_sigmask(SIG_SETMASK, &oldmask, NULL));


// ===== SZCZEGOLNE PRZYPADKI =====

// Zablokowanie wszystkich mozliwych sygnalow
// SIGKILL i SIGSTOP nie moga zostac zablokowane
sigfillset(&mask);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));


// Odblokowanie wszystkich sygnalow
sigemptyset(&mask);

HANDLE_ERR(pthread_sigmask(SIG_SETMASK, &mask, NULL));


// Zablokowanie wszystkich mozliwych sygnalow poza SIGINT
sigfillset(&mask);
sigdelset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_SETMASK, &mask, NULL));


// ===== OCZEKIWANIE NA SYGNALY =====

// Oczekiwanie na jeden sygnal
sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

int sig;

HANDLE_ERR(sigwait(&mask, &sig));

printf("Odebrano SIGUSR1\n");


// Oczekiwanie na kilka rodzajow sygnalow w petli
sigemptyset(&mask);
sigaddset(&mask, SIGUSR1);
sigaddset(&mask, SIGUSR2);
sigaddset(&mask, SIGINT);

HANDLE_ERR(pthread_sigmask(SIG_BLOCK, &mask, NULL));

while (1)
{
    HANDLE_ERR(sigwait(&mask, &sig));

    if (sig == SIGUSR1)
    {
        printf("Odebrano SIGUSR1\n");
    }
    else if (sig == SIGUSR2)
    {
        printf("Odebrano SIGUSR2\n");
    }
    else if (sig == SIGINT)
    {
        printf("Odebrano SIGINT\n");
        break;
    }
}


// ===== WYSYLANIE SYGNALOW =====

// Wyslanie sygnalu do konkretnego procesu
if (kill(pid, SIGUSR1) == -1)
    ERR("kill");


// Wyslanie sygnalu do wlasnego procesu
if (kill(getpid(), SIGUSR1) == -1)
    ERR("kill");


// Wyslanie sygnalu do grupy procesow nadawcy
if (kill(0, SIGUSR1) == -1)
    ERR("kill");


// Sprawdzenie istnienia procesu i uprawnien
// Bez faktycznego wysylania sygnalu
if (kill(pid, 0) == -1)
    ERR("kill");


// Wyslanie sygnalu do konkretnego watku
HANDLE_ERR(pthread_kill(tid, SIGUSR1));


// Wyslanie sygnalu do samego siebie jako watku
HANDLE_ERR(pthread_kill(pthread_self(), SIGUSR1));


// ===== NAJWAZNIEJSZE ZASADY =====

// sigemptyset  - oproznia zbior
// sigfillset   - wypelnia zbior
// sigaddset    - dodaje sygnal do zbioru
// sigdelset    - usuwa sygnal ze zbioru
// sigismember  - sprawdza przynaleznosc do zbioru

// SIG_BLOCK    - dodaje blokady do aktualnej maski
// SIG_UNBLOCK  - usuwa blokady z aktualnej maski
// SIG_SETMASK  - zastepuje cala aktualna maske

// pthread_sigmask zmienia maske tylko aktualnego watku.

// Nowe watki dziedzicza kopie maski watku tworzacego.

// Sygnaly, na ktore czekamy przez sigwait(),
// powinny byc zablokowane.

// sigwait() zwraca kod bledu lub 0,
// a numer odebranego sygnalu zapisuje przez drugi argument.

// Przed utworzeniem watkow blokujemy w main()
// sygnaly, ktore chcemy obslugiwac przez sigwait().
