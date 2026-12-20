#include "worker.h"

#include <errno.h>
#include <pthread.h>
#include <sodium.h>
#include <sys/eventfd.h>
#include <unistd.h>

enum { CAPACITY = 16 };
static pthread_t thread;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t available = PTHREAD_COND_INITIALIZER;
static int notify_fd;
static bool stopping;

// Chỉ có một worker nên kết quả luôn theo thứ tự nhận việc.
// Một vị trí được giữ từ khi nhận yêu cầu đến khi luồng mạng lấy kết quả.
static AuthRequest requests[CAPACITY];
static AuthResult results[CAPACITY];
static unsigned submitted, completed, collected;

static void *run(void *unused)
{
    (void)unused;
    for (;;) {
        pthread_mutex_lock(&lock);
        while (!stopping && completed == submitted)
            pthread_cond_wait(&available, &lock);
        if (stopping) {
            pthread_mutex_unlock(&lock);
            break;
        }
        unsigned slot = completed % CAPACITY;
        pthread_mutex_unlock(&lock);

        // Không giữ khóa trong lúc băm hoặc truy vấn SQLite.
        account_execute(&requests[slot], &results[slot]);
        sodium_memzero(&requests[slot], sizeof(requests[slot]));

        pthread_mutex_lock(&lock);
        completed++;
        pthread_mutex_unlock(&lock);
        while (eventfd_write(notify_fd, 1) < 0 && errno == EINTR) {}
    }
    return NULL;
}

int worker_start(void)
{
    if (!account_open())
        return -1;
    notify_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (notify_fd < 0 || pthread_create(&thread, NULL, run, NULL) != 0) {
        if (notify_fd >= 0)
            close(notify_fd);
        account_close();
        return -1;
    }
    return notify_fd;
}

bool worker_submit(const AuthRequest *request)
{
    pthread_mutex_lock(&lock);
    bool accepted = submitted - collected < CAPACITY;
    if (accepted) {
        requests[submitted % CAPACITY] = *request;
        submitted++;
        pthread_cond_signal(&available);
    }
    pthread_mutex_unlock(&lock);
    return accepted;
}

bool worker_result(AuthResult *result)
{
    pthread_mutex_lock(&lock);
    bool ready = collected != completed;
    if (ready) {
        *result = results[collected % CAPACITY];
        collected++;
    }
    pthread_mutex_unlock(&lock);
    return ready;
}

void worker_stop(void)
{
    pthread_mutex_lock(&lock);
    stopping = true;
    pthread_cond_signal(&available);
    pthread_mutex_unlock(&lock);
    pthread_join(thread, NULL);
    sodium_memzero(requests, sizeof(requests));
    close(notify_fd);
    account_close();
}
