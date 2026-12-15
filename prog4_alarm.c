
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define DEFAULT_STUDENT_COUNT 100

#define ERR(source) \
    (perror(source), fprintf(stderr, "%s:%d\n", \
    __FILE__, __LINE__), exit(EXIT_FAILURE))

#define HANDLE_ERR(func)                                      \
    do                                                        \
    {                                                         \
        int result = (func);                                  \
        if (result != 0)                                      \
        {                                                     \
            fprintf(stderr, "%s: %s (%s:%d)\n",                \
                    #func, strerror(result),                  \
                    __FILE__, __LINE__);                      \
            exit(EXIT_FAILURE);                               \
        }                                                     \
    } while (0)


// Struktura listy studentow
typedef struct studentList
{
    bool *removed;
    pthread_t *thStudents;

    int count;
    int present;

} studentsList_t;


// Wspoldzielone liczniki i mutexy
typedef struct yearCounters
{
    int values[4];

    pthread_mutex_t mxCounters[4];

} yearCounters_t;


// Indywidualne argumenty studenta
typedef struct argsModify
{
    yearCounters_t *pYearCounters;

    int year;

} argsModify_t;


// Argumenty watku obslugujacego SIGALRM
typedef struct argsAlarm
{
    pthread_t tid;

    sigset_t mask;

    bool quitFlag;

    pthread_mutex_t mxQuitFlag;

} argsAlarm_t;


// Spanie przez podana liczbe milisekund
void msleep(unsigned int ms)
{
    struct timespec req;

    req.tv_sec = ms / 1000;
    req.tv_nsec = (ms % 1000) * 1000000L;

    while (nanosleep(&req, &req) == -1)
    {
        if (errno != EINTR)
            ERR("nanosleep");
    }
}


// Zwiekszanie licznika roku
void increment_counter(argsModify_t *args)
{
    yearCounters_t *counters = args->pYearCounters;

    int year = args->year;

    HANDLE_ERR(pthread_mutex_lock(
        &counters->mxCounters[year]));

    counters->values[year]++;

    HANDLE_ERR(pthread_mutex_unlock(
        &counters->mxCounters[year]));
}


// Zmniejszanie licznika roku - cleanup handler
void decrement_counter(void *voidArgs)
{
    argsModify_t *args = voidArgs;

    yearCounters_t *counters = args->pYearCounters;

    int year = args->year;

    HANDLE_ERR(pthread_mutex_lock(
        &counters->mxCounters[year]));

    counters->values[year]--;

    HANDLE_ERR(pthread_mutex_unlock(
        &counters->mxCounters[year]));
}


// Funkcja watku studenta
void *student_life(void *voidArgs)
{
    HANDLE_ERR(pthread_setcanceltype(
        PTHREAD_CANCEL_DEFERRED, NULL));

    argsModify_t args;

    args.pYearCounters = voidArgs;

    for (args.year = 0; args.year < 3; args.year++)
    {
        increment_counter(&args);

        pthread_cleanup_push(decrement_counter, &args);

        msleep(1000);

        pthread_cleanup_pop(1);
    }

    // Student zostaje inzynierem
    increment_counter(&args);

    return NULL;
}


// Funkcja watku obslugujacego SIGALRM
void *alarm_handling(void *voidArgs)
{
    argsAlarm_t *args = voidArgs;

    int signo;

    // Oczekiwanie na SIGALRM
    HANDLE_ERR(sigwait(&args->mask, &signo));

    // Ustawienie flagi STOP
    HANDLE_ERR(pthread_mutex_lock(&args->mxQuitFlag));

    args->quitFlag = true;

    HANDLE_ERR(pthread_mutex_unlock(&args->mxQuitFlag));

    return NULL;
}


// Losowanie studenta do anulowania
void kick_student(studentsList_t *studentsList)
{
    if (studentsList->present == 0)
        return;

    int index = rand() % studentsList->present;

    int curIndex = 0;

    for (int i = 0; i < studentsList->count; i++)
    {
        if (studentsList->removed[i] == false)
        {
            if (curIndex == index)
            {
                HANDLE_ERR(pthread_cancel(
                    studentsList->thStudents[i]));

                studentsList->removed[i] = true;

                studentsList->present--;

                break;
            }

            curIndex++;
        }
    }
}


int main(int argc, char **argv)
{
    // Przygotowanie listy studentow
    studentsList_t studentsList;

    studentsList.count = DEFAULT_STUDENT_COUNT;

    // Odczyt argumentow
    if (argc >= 2)
    {
        char *end;

        long count = strtol(argv[1], &end, 10);

        if (end == argv[1] || *end != '\0' ||
            count <= 0 || count > 100)
        {
            fprintf(stderr, "Invalid student count\n");

            exit(EXIT_FAILURE);
        }

        studentsList.count = (int)count;
    }

    studentsList.present = studentsList.count;

    // Inicjalizacja licznikow i mutexow
    yearCounters_t counters;

    for (int i = 0; i < 4; i++)
    {
        counters.values[i] = 0;

        HANDLE_ERR(pthread_mutex_init(
            &counters.mxCounters[i], NULL));
    }

    // Alokacja tablic
    studentsList.thStudents =
        malloc(sizeof(pthread_t) * studentsList.count);

    studentsList.removed =
        calloc(studentsList.count, sizeof(bool));

    if (studentsList.thStudents == NULL ||
        studentsList.removed == NULL)
    {
        ERR("Allocation failed");
    }

    // Argumenty watku sygnalowego
    argsAlarm_t alarmArgs = {
        .quitFlag = false,
        .mxQuitFlag = PTHREAD_MUTEX_INITIALIZER
    };

    // Przygotowanie zbioru sygnalow
    if (sigemptyset(&alarmArgs.mask) == -1)
        ERR("sigemptyset");

    if (sigaddset(&alarmArgs.mask, SIGALRM) == -1)
        ERR("sigaddset");

    // Blokowanie SIGALRM przed utworzeniem watkow
    HANDLE_ERR(pthread_sigmask(
        SIG_BLOCK, &alarmArgs.mask, NULL));

    // Utworzenie watku sygnalowego
    HANDLE_ERR(pthread_create(
        &alarmArgs.tid, NULL,
        alarm_handling, &alarmArgs));

    // Utworzenie wszystkich studentow
    for (int i = 0; i < studentsList.count; i++)
    {
        HANDLE_ERR(pthread_create(
            &studentsList.thStudents[i],
            NULL,
            student_life,
            &counters));
    }

    srand(time(NULL));

    // Uruchomienie alarmu na 4 sekundy
    alarm(4);

    // Glowna petla programu
    while (true)
    {
        msleep(rand() % 201 + 100);

        HANDLE_ERR(pthread_mutex_lock(
            &alarmArgs.mxQuitFlag));

        if (alarmArgs.quitFlag)
        {
            HANDLE_ERR(pthread_mutex_unlock(
                &alarmArgs.mxQuitFlag));

            break;
        }

        // Losowanie studenta do anulowania
        kick_student(&studentsList);

        HANDLE_ERR(pthread_mutex_unlock(
            &alarmArgs.mxQuitFlag));
    }

    // Oczekiwanie na watek sygnalowy
    HANDLE_ERR(pthread_join(alarmArgs.tid, NULL));

    // Oczekiwanie na wszystkich studentow
    int kickedCount = 0;

    for (int i = 0; i < studentsList.count; i++)
    {
        void *result;

        HANDLE_ERR(pthread_join(
            studentsList.thStudents[i], &result));

        if (result == PTHREAD_CANCELED)
            kickedCount++;
    }

    // Wypisanie wynikow
    printf("First year: %d\n", counters.values[0]);
    printf("Second year: %d\n", counters.values[1]);
    printf("Third year: %d\n", counters.values[2]);
    printf("Engineers: %d\n", counters.values[3]);
    printf("Kicked students: %d\n", kickedCount);

    // Niszczenie mutexow
    for (int i = 0; i < 4; i++)
    {
        HANDLE_ERR(pthread_mutex_destroy(
            &counters.mxCounters[i]));
    }

    HANDLE_ERR(pthread_mutex_destroy(
        &alarmArgs.mxQuitFlag));

    // Zwalnianie pamieci
    free(studentsList.removed);
    free(studentsList.thStudents);

    return EXIT_SUCCESS;
}
