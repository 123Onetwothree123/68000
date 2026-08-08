/* sys/lock.h —— 混合 shim：原版 newlib 哑锁 + RTEMS 线程锁类型
 *
 * 背景：RTEMS 6 的 cpukit 假定 newlib 是带 RTEMS 补丁的版本
 * （newlib/libc/sys/rtems/include/sys/lock.h），其中定义了
 * struct _Mutex_Control 等由 cpukit 实现的锁类型。
 * 本机 m68k-elf-newlib 是原版（非 REARGETABLE_LOCKING，_LOCK_T=int），
 * 已安装的 libc.a 按此布局编译（FILE 内嵌 _lock 为 int），
 * 因此这里保留原版锁语义，仅追加 RTEMS 需要的类型/宏/原型，
 * 保证与 libc.a 的二进制布局完全兼容。
 *
 * 前半部分与 /usr/m68k-elf/include/sys/lock.h 一致；
 * 后半部分取自 newlib 4.6 libc/sys/rtems/include/sys/lock.h
 * （去掉对 _LOCK_T/_LOCK_RECURSIVE_T 的重定义）。
 */
#ifndef __SYS_LOCK_H__
#define __SYS_LOCK_H__

/* dummy lock routines for single-threaded aps */

#include <newlib.h>
#include <_ansi.h>

#if !defined(_RETARGETABLE_LOCKING)

typedef int _LOCK_T;
typedef int _LOCK_RECURSIVE_T;

#define __LOCK_INIT(class,lock) static int lock = 0;
#define __LOCK_INIT_RECURSIVE(class,lock) static int lock = 0;
#define __lock_init(lock) ((void) 0)
#define __lock_init_recursive(lock) ((void) 0)
#define __lock_close(lock) ((void) 0)
#define __lock_close_recursive(lock) ((void) 0)
#define __lock_acquire(lock) ((void) 0)
#define __lock_acquire_recursive(lock) ((void) 0)
#define __lock_try_acquire(lock) ((void) 0)
#define __lock_try_acquire_recursive(lock) ((void) 0)
#define __lock_release(lock) ((void) 0)
#define __lock_release_recursive(lock) ((void) 0)

#else

#ifdef __cplusplus
extern "C" {
#endif

struct __lock;
typedef struct __lock * _LOCK_T;
#define _LOCK_RECURSIVE_T _LOCK_T

#define __LOCK_INIT(class,lock) extern struct __lock __lock_ ## lock; \
	class _LOCK_T lock = &__lock_ ## lock
#define __LOCK_INIT_RECURSIVE(class,lock) __LOCK_INIT(class,lock)

extern void __retarget_lock_init(_LOCK_T *lock);
#define __lock_init(lock) __retarget_lock_init(&lock)
extern void __retarget_lock_init_recursive(_LOCK_T *lock);
#define __lock_init_recursive(lock) __retarget_lock_init_recursive(&lock)
extern void __retarget_lock_close(_LOCK_T lock);
#define __lock_close(lock) __retarget_lock_close(lock)
extern void __retarget_lock_close_recursive(_LOCK_T lock);
#define __lock_close_recursive(lock) __retarget_lock_close_recursive(lock)
extern void __retarget_lock_acquire(_LOCK_T lock);
#define __lock_acquire(lock) __retarget_lock_acquire(lock)
extern void __retarget_lock_acquire_recursive(_LOCK_T lock);
#define __lock_acquire_recursive(lock) __retarget_lock_acquire_recursive(lock)
extern int __retarget_lock_try_acquire(_LOCK_T lock);
#define __lock_try_acquire(lock) __retarget_lock_try_acquire(lock)
extern int __retarget_lock_try_acquire_recursive(_LOCK_T lock);
#define __lock_try_acquire_recursive(lock) __retarget_lock_try_acquire_recursive(lock)
extern void __retarget_lock_release(_LOCK_T lock);
#define __lock_release(lock) __retarget_lock_release(lock)
extern void __retarget_lock_release_recursive(_LOCK_T lock);
#define __lock_release_recursive(lock) __retarget_lock_release_recursive(lock)

#ifdef __cplusplus
}
#endif

#endif /* !defined(_RETARGETABLE_LOCKING) */

/* === RTEMS 扩展（cpukit 实现的自旋/互斥/条件变量/信号量/futex） === */

#include <sys/cdefs.h>
#include <stddef.h>
#include <machine/_default_types.h>

__BEGIN_DECLS

struct timespec;

struct _Thread_Control;

struct _Thread_queue_Heads;

struct _Ticket_lock_Control {
	unsigned int _next_ticket;
	unsigned int _now_serving;
};

struct _Thread_queue_Queue {
	struct _Ticket_lock_Control _Lock;
	struct _Thread_queue_Heads *_heads;
	struct _Thread_Control *_owner;
	const char *_name;
};

struct _Mutex_Control {
	struct _Thread_queue_Queue _Queue;
};

struct _Mutex_recursive_Control {
	struct _Mutex_Control _Mutex;
	unsigned int _nest_level;
};

struct _Condition_Control {
	struct _Thread_queue_Queue _Queue;
};

struct _Semaphore_Control {
	struct _Thread_queue_Queue _Queue;
	unsigned int _count;
};

struct _Futex_Control {
	struct _Thread_queue_Queue _Queue;
};

#define _TICKET_LOCK_INITIALIZER { 0, 0 }

#define _THREAD_QUEUE_INITIALIZER { _TICKET_LOCK_INITIALIZER, 0, 0, 0 }

#define _THREAD_QUEUE_NAMED_INITIALIZER(_name) \
    { _TICKET_LOCK_INITIALIZER, 0, 0, _name }

#define _MUTEX_INITIALIZER { _THREAD_QUEUE_INITIALIZER }

#define _MUTEX_NAMED_INITIALIZER(_name) \
    { _THREAD_QUEUE_NAMED_INITIALIZER(_name) }

#define _MUTEX_RECURSIVE_INITIALIZER { _MUTEX_INITIALIZER, 0 }

#define _MUTEX_RECURSIVE_NAMED_INITIALIZER(_name) \
    { _MUTEX_NAMED_INITIALIZER(_name), 0 }

#define _CONDITION_INITIALIZER { _THREAD_QUEUE_INITIALIZER }

#define _CONDITION_NAMED_INITIALIZER(_name) \
    { _THREAD_QUEUE_NAMED_INITIALIZER(_name) }

#define _SEMAPHORE_INITIALIZER(_count) { _THREAD_QUEUE_INITIALIZER, _count }

#define _SEMAPHORE_NAMED_INITIALIZER(_name, _count) \
    { _THREAD_QUEUE_NAMED_INITIALIZER(_name), _count }

#define _FUTEX_INITIALIZER { _THREAD_QUEUE_INITIALIZER }

#define _FUTEX_NAMED_INITIALIZER(_name) \
    { _THREAD_QUEUE_NAMED_INITIALIZER(_name) }

static __inline void
_Mutex_Initialize(struct _Mutex_Control *_mutex)
{
	struct _Mutex_Control _init = _MUTEX_INITIALIZER;

	*_mutex = _init;
}

static __inline void
_Mutex_Initialize_named(struct _Mutex_Control *_mutex, const char *_name)
{
	struct _Mutex_Control _init = _MUTEX_NAMED_INITIALIZER(_name);

	*_mutex = _init;
}

static __inline void
_Mutex_Set_name(struct _Mutex_Control *_mutex, const char *_name)
{

	_mutex->_Queue._name = _name;
}

static __inline const char *
_Mutex_Get_name(const struct _Mutex_Control *_mutex)
{

	return (_mutex->_Queue._name);
}

void _Mutex_Acquire(struct _Mutex_Control *);

int _Mutex_Acquire_timed(struct _Mutex_Control *, const struct timespec *);

int _Mutex_Acquire_timed_ticks(struct _Mutex_Control *, __uint32_t);

int _Mutex_Try_acquire(struct _Mutex_Control *);

void _Mutex_Release(struct _Mutex_Control *);

static __inline void
_Mutex_Destroy(struct _Mutex_Control *_mutex)
{

	(void)_mutex;
}

static __inline void
_Mutex_recursive_Initialize(struct _Mutex_recursive_Control *_mutex)
{
	struct _Mutex_recursive_Control _init = _MUTEX_RECURSIVE_INITIALIZER;

	*_mutex = _init;
}

static __inline void
_Mutex_recursive_Initialize_named(struct _Mutex_recursive_Control *_mutex,
    const char *_name)
{
	struct _Mutex_recursive_Control _init =
	    _MUTEX_RECURSIVE_NAMED_INITIALIZER(_name);

	*_mutex = _init;
}

static __inline void
_Mutex_recursive_Set_name(struct _Mutex_recursive_Control *_mutex, const char *_name)
{

	_mutex->_Mutex._Queue._name = _name;
}

static __inline const char *
_Mutex_recursive_Get_name(const struct _Mutex_recursive_Control *_mutex)
{

	return (_mutex->_Mutex._Queue._name);
}

void _Mutex_recursive_Acquire(struct _Mutex_recursive_Control *);

int _Mutex_recursive_Acquire_timed(struct _Mutex_recursive_Control *,
    const struct timespec *);

int _Mutex_recursive_Acquire_timed_ticks(struct _Mutex_recursive_Control *,
    __uint32_t);

int _Mutex_recursive_Try_acquire(struct _Mutex_recursive_Control *);

void _Mutex_recursive_Release(struct _Mutex_recursive_Control *);

static __inline void
_Mutex_recursive_Destroy(struct _Mutex_recursive_Control *_mutex)
{

	(void)_mutex;
}

static __inline void
_Condition_Initialize(struct _Condition_Control *_cond)
{
	struct _Condition_Control _init = _CONDITION_INITIALIZER;

	*_cond = _init;
}

static __inline void
_Condition_Initialize_named(struct _Condition_Control *_cond,
    const char *_name)
{
	struct _Condition_Control _init = _CONDITION_NAMED_INITIALIZER(_name);

	*_cond = _init;
}

static __inline void
_Condition_Set_name(struct _Condition_Control *_condition, const char *_name)
{

	_condition->_Queue._name = _name;
}

static __inline const char *
_Condition_Get_name(const struct _Condition_Control *_condition)
{

	return (_condition->_Queue._name);
}

void _Condition_Wait(struct _Condition_Control *, struct _Mutex_Control *);

int _Condition_Wait_timed(struct _Condition_Control *,
    struct _Mutex_Control *, const struct timespec *);

int _Condition_Wait_timed_ticks(struct _Condition_Control *,
    struct _Mutex_Control *, __uint32_t);

void _Condition_Wait_recursive(struct _Condition_Control *,
    struct _Mutex_recursive_Control *);

int _Condition_Wait_recursive_timed(struct _Condition_Control *,
    struct _Mutex_recursive_Control *, const struct timespec *);

int _Condition_Wait_recursive_timed_ticks(struct _Condition_Control *,
    struct _Mutex_recursive_Control *, __uint32_t);

void _Condition_Signal(struct _Condition_Control *);

void _Condition_Broadcast(struct _Condition_Control *);

static __inline void
_Condition_Destroy(struct _Condition_Control *_cond)
{

	(void)_cond;
}

static __inline void
_Semaphore_Initialize(struct _Semaphore_Control *_semaphore,
    unsigned int _count)
{
	struct _Semaphore_Control _init = _SEMAPHORE_INITIALIZER(_count);

	*_semaphore = _init;
}

static __inline void
_Semaphore_Initialize_named(struct _Semaphore_Control *_semaphore,
    const char *_name, unsigned int _count)
{
	struct _Semaphore_Control _init =
	    _SEMAPHORE_NAMED_INITIALIZER(_name, _count);

	*_semaphore = _init;
}

static __inline void
_Semaphore_Set_name(struct _Semaphore_Control *_semaphore, const char *_name)
{

	_semaphore->_Queue._name = _name;
}

static __inline const char *
_Semaphore_Get_name(const struct _Semaphore_Control *_semaphore)
{

	return (_semaphore->_Queue._name);
}

void _Semaphore_Wait(struct _Semaphore_Control *);

int _Semaphore_Wait_timed(struct _Semaphore_Control *,
    const struct timespec *);

int _Semaphore_Wait_timed_ticks(struct _Semaphore_Control *, __uint32_t);

int _Semaphore_Try_wait(struct _Semaphore_Control *);

void _Semaphore_Post(struct _Semaphore_Control *);

void _Semaphore_Post_binary(struct _Semaphore_Control *);

static __inline void
_Semaphore_Destroy(struct _Semaphore_Control *_semaphore)
{

	(void)_semaphore;
}

static __inline void
_Futex_Initialize(struct _Futex_Control *_futex)
{
	struct _Futex_Control _init = _FUTEX_INITIALIZER;

	*_futex = _init;
}

static __inline void
_Futex_Initialize_named(struct _Futex_Control *_futex, const char *_name)
{
	struct _Futex_Control _init = _FUTEX_NAMED_INITIALIZER(_name);

	*_futex = _init;
}

static __inline void
_Futex_Set_name(struct _Futex_Control *_futex, const char *_name)
{

	_futex->_Queue._name = _name;
}

static __inline const char *
_Futex_Get_name(const struct _Futex_Control *_futex)
{

	return (_futex->_Queue._name);
}

int _Futex_Wait(struct _Futex_Control *, int *, int);

int _Futex_Wake(struct _Futex_Control *, int);

static __inline void
_Futex_Destroy(struct _Futex_Control *_futex)
{

	(void)_futex;
}

int _Sched_Count(void);

int _Sched_Index(void);

int _Sched_Name_to_index(const char *, size_t);

int _Sched_Processor_count(int);

__END_DECLS

#endif /* __SYS_LOCK_H__ */
