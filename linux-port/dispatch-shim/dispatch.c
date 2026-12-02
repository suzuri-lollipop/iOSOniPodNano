/*
 * Serial pthread implementation for the dispatch shim (see dispatch.h).
 * Correctness over concurrency: ld64 stays single-threaded with this shim.
 */
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t once_lock = PTHREAD_MUTEX_INITIALIZER;

static void *fake_queue(void)
{
    /* queues/groups are opaque tokens; never dereferenced */
    return (void *)(intptr_t)0x1;
}

dispatch_queue_t dispatch_get_global_queue(long priority, unsigned long flags)
{
    (void)priority; (void)flags;
    return fake_queue();
}

dispatch_queue_t dispatch_queue_create(const char *label, dispatch_queue_attr_t attr)
{
    (void)attr;
    if (label) {
        char *dup = strdup(label);
        if (dup) return (dispatch_queue_t)dup;
    }
    return fake_queue();
}

void dispatch_apply(size_t iterations, dispatch_queue_t queue, dispatch_function_t work)
{
    (void)queue;
    for (size_t i = 0; i < iterations; i++)
        work(i);
}

void dispatch_once_f(dispatch_once_t *predicate, void *context, void (*function)(void *))
{
    pthread_mutex_lock(&once_lock);
    if (*predicate == 0) {
        function(context);
        __atomic_store_n(predicate, 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&once_lock);
}

void dispatch_once(dispatch_once_t *predicate, dispatch_block_t block)
{
    pthread_mutex_lock(&once_lock);
    if (*predicate == 0) {
        block();
        __atomic_store_n(predicate, 1, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&once_lock);
}

void dispatch_sync(dispatch_queue_t queue, dispatch_block_t block)
{
    (void)queue;
    block();
}

void dispatch_async(dispatch_queue_t queue, dispatch_block_t block)
{
    (void)queue;
    block();
}

struct shim_group {
    pthread_mutex_t m;
    pthread_cond_t  c;
    long count;
};

dispatch_group_t dispatch_group_create(void)
{
    struct shim_group *g = (struct shim_group *)calloc(1, sizeof(*g));
    if (!g) return NULL;
    pthread_mutex_init(&g->m, NULL);
    pthread_cond_init(&g->c, NULL);
    return (dispatch_group_t)g;
}

void dispatch_group_enter(dispatch_group_t group)
{
    struct shim_group *g = (struct shim_group *)group;
    if (!g) return;
    pthread_mutex_lock(&g->m);
    g->count++;
    pthread_mutex_unlock(&g->m);
}

void dispatch_group_leave(dispatch_group_t group)
{
    struct shim_group *g = (struct shim_group *)group;
    if (!g) return;
    pthread_mutex_lock(&g->m);
    if (--g->count == 0)
        pthread_cond_broadcast(&g->c);
    pthread_mutex_unlock(&g->m);
}

long dispatch_group_wait(dispatch_group_t group, dispatch_time_t timeout)
{
    struct shim_group *g = (struct shim_group *)group;
    (void)timeout;
    if (!g) return 0;
    pthread_mutex_lock(&g->m);
    while (g->count != 0)
        pthread_cond_wait(&g->c, &g->m);
    pthread_mutex_unlock(&g->m);
    return 0;
}

void _dispatch_shim_invoke(void *context)
{
    dispatch_block_t b = *(dispatch_block_t *)context;
    b();
}

void dispatch_group_async_f(dispatch_group_t group, dispatch_queue_t queue,
                            void *context, void (*work)(void *))
{
    (void)queue;
    dispatch_group_enter(group);
    work(context);            /* run inline; wait() then just sees count 0 */
    dispatch_group_leave(group);
}
