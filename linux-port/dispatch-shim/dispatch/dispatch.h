/*
 * Minimal libdispatch compatibility shim for building cctools-port/ld64
 * on Linux. ld64 only uses dispatch_apply / dispatch_once / dispatch_sync /
 * dispatch_group_* (see ld64 src); this header + dispatch.c implement those
 * serially on top of plain pthreads. Not a real GCD implementation.
 */
#ifndef DISPATCH_DISPATCH_H
#define DISPATCH_DISPATCH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef long                 dispatch_once_t;
typedef uint64_t             dispatch_time_t;
typedef void                *dispatch_object_t;
typedef void                *dispatch_queue_t;
typedef void                *dispatch_queue_global_t;
typedef void                *dispatch_queue_attr_t;
typedef void                *dispatch_group_t;
typedef void (^dispatch_block_t)(void);
typedef void (^dispatch_function_t)(size_t);

#define DISPATCH_APPLY_AUTO          ((dispatch_queue_t)0)
#define DISPATCH_QUEUE_SERIAL        ((dispatch_queue_attr_t)0)
#define DISPATCH_QUEUE_CONCURRENT    ((dispatch_queue_attr_t)1)
#define DISPATCH_QUEUE_PRIORITY_HIGH 2
#define DISPATCH_TIME_FOREVER        (~0ULL)

dispatch_queue_t dispatch_get_global_queue(long priority, unsigned long flags);
dispatch_queue_t dispatch_queue_create(const char *label, dispatch_queue_attr_t attr);

void dispatch_apply(size_t iterations, dispatch_queue_t queue, dispatch_function_t work);
void dispatch_once(dispatch_once_t *predicate, dispatch_block_t block);
void dispatch_once_f(dispatch_once_t *predicate, void *context, void (*function)(void *));
void dispatch_sync(dispatch_queue_t queue, dispatch_block_t block);
void dispatch_async(dispatch_queue_t queue, dispatch_block_t block);

dispatch_group_t dispatch_group_create(void);
long dispatch_group_wait(dispatch_group_t group, dispatch_time_t timeout);
void dispatch_group_enter(dispatch_group_t group);
void dispatch_group_leave(dispatch_group_t group);

/* backing call for the dispatch_group_async macro: runs the block inline.
 * Route through a named temp: C++ refuses & of an rvalue block literal. */
void _dispatch_shim_invoke(void *context);
void dispatch_group_async_f(dispatch_group_t group, dispatch_queue_t queue,
                            void *context, void (*work)(void *));
#define dispatch_group_async(group, queue, block) \
    do { \
        dispatch_block_t _dispatch_shim_b = (block); \
        dispatch_group_async_f((group), (queue), (void *)&_dispatch_shim_b, \
                               &_dispatch_shim_invoke); \
    } while (0)

/* objects here are plain tokens; nothing to free */
#define dispatch_release(obj) ((void)(obj))
#define dispatch_retain(obj)  ((void)(obj))

#ifdef __cplusplus
}
#endif

#endif /* DISPATCH_DISPATCH_H */
