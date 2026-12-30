/* SPDX-License-Identifier: MIT */
/*
 * The libdrm of xf86drm.h for Mesa's Panfrost on HakiOS: Linux's panfrost requests, answered with the kernel's own
 * service "HakiosMali" (include/board/mali.h). The interface in xf86drm.h, and the patches that have Mesa call it, are
 * upstream HakiOS's (MIT); its kernel service speaks Linux's requests itself, ours does not, so here they are put into
 * ours:
 *
 *   CREATE_BO   HAKIOS_MALI_NEW. The kernel maps new memory into the program as it makes it: mapping one is only telling
 *               where it is. A growing buffer (the tiler's heap) is made whole.
 *   SUBMIT      a pass of one chain. It waits for what Linux's would: the fences named, and the last pass of each buffer
 *               it uses (there every buffer of a job is taken as written).
 *   syncobjs    are kept here: a fence is a pass's number, and passes end in order.
 *   surfaces    an IOSurface comes in by its ID, where Linux has a file descriptor. The kernel keeps its caches right,
 *               has other programs' passes wait for ours, and tells the display when it is drawn.
 */
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef HAKIOS_DRM_TEST          /* (workbench: the kernel's half is the test's) */
#include "hakios_drm_test.h"
#else
#include <IOKit/IOKitLib.h>
#include <IOSurface/IOSurfaceRef.h>
#endif

#include "xf86drm.h"
#include "drm-uapi/panfrost_drm.h"
#include "hakios_mali.h"        /* include/board/mali.h, put here by external/osmesa/build.sh */

int64_t os_time_get_nano(void); /* Mesa's util/os_time.c: the clock its deadlines are on */

#define MOST_BUFFERS    65536
#define MOST_FENCES     4096
#define MOST_FILES      1024

struct buffer {
	uint8_t *cpu;
	uint64_t gpu, size, last;       /* last: the number of the last pass that uses it */
	uint32_t surface;               /* its ID, 0: none */
	bool there;
	struct hakios_drm_surface like; /* a surface's */
};

static io_connect_t service;
static int service_fd = -1;
static struct hakios_mali_info chip;
static const volatile struct hakios_mali_shown *shown;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;        /* all below */
static pthread_mutex_t give_lock = PTHREAD_MUTEX_INITIALIZER;   /* held over a pass's giving: its number is known before */
static struct buffer buffers[MOST_BUFFERS + 1];                 /* by the kernel's handle */
static struct { bool there; uint64_t pass; } fences[MOST_FENCES + 1];
static uint64_t file_fence[MOST_FILES];
static uint64_t given;
static uint64_t failed_said, faults;

static int
fail(int error)
{
	if (error != 0) {
		errno = error;
		return -1;
	}
	return 0;
}

static int
ask(uint32_t what, void *structure, size_t size)
{
	size_t back = size;
	const bool open = what == HAKIOS_MALI_OPEN;     /* (only an answer) */

	switch (IOConnectCallStructMethod(service, what, open ? NULL : structure, open ? 0 : size, structure, &back)) {
	case 0:
		return 0;
	case kIOReturnNoMemory:
	case kIOReturnNoSpace:
		return ENOMEM;
	case kIOReturnBadArgument:
		return EINVAL;
	default:
		return EIO;
	}
}

/* ---- the device --------------------------------------------------------------------------------------------------- */

int
drmOpenWithType(const char *name, const char *busid, int type)
{
	struct hakios_mali_open open_ = { 0 };
	io_service_t found;

	(void)busid;
	(void)type;
	if (strcmp(name, "panfrost") != 0) {
		return -1;
	}
	pthread_mutex_lock(&lock);
	if (service_fd < 0 && (found = IOServiceGetMatchingService(0, IOServiceMatching("HakiosMali"))) != 0) {
		if (IOServiceOpen(found, mach_task_self(), 0, &service) == 0) {
			if (ask(HAKIOS_MALI_OPEN, &open_, sizeof(open_)) == 0 && open_.shown != 0) {
				chip = open_.info;
				shown = (const volatile struct hakios_mali_shown *)(uintptr_t)open_.shown;
				service_fd = open("/dev/null", O_RDWR | O_CLOEXEC);     /* a number that means nothing: there is one GPU */
			}
			if (service_fd < 0) {
				IOServiceClose(service);
			}
		}
		IOObjectRelease(found);
	}
	pthread_mutex_unlock(&lock);
	return service_fd >= 0 ? dup(service_fd) : -1;
}

/* panfrost 1.2: growing and no-exec buffers and MADVISE; not 1.3's times */
drmVersionPtr
drmGetVersion(int fd)
{
	drmVersionPtr version = calloc(1, sizeof(*version));

	(void)fd;
	if (version != NULL) {
		version->version_major = 1;
		version->version_minor = 2;
		version->name = strdup("panfrost");
		version->name_len = (int)strlen("panfrost");
		version->date = strdup("");
		version->desc = strdup("Mali on HakiOS");
		version->desc_len = (int)strlen("Mali on HakiOS");
	}
	return version;
}

void
drmFreeVersion(drmVersionPtr version)
{
	if (version != NULL) {
		free(version->name);
		free(version->date);
		free(version->desc);
		free(version);
	}
}

int
drmGetCap(int fd, uint64_t capability, uint64_t *value)
{
	(void)fd;
	(void)capability;
	*value = 0;
	return 0;
}

static int
get_param(struct drm_panfrost_get_param *p)
{
	switch (p->param) {
	case DRM_PANFROST_PARAM_GPU_PROD_ID:            p->value = chip.gpu_id >> 16; break;
	case DRM_PANFROST_PARAM_GPU_REVISION:           p->value = chip.gpu_id & 0xffff; break;
	case DRM_PANFROST_PARAM_SHADER_PRESENT:         p->value = chip.shader_present; break;
	case DRM_PANFROST_PARAM_TILER_PRESENT:          p->value = chip.tiler_present; break;
	case DRM_PANFROST_PARAM_L2_PRESENT:             p->value = chip.l2_present; break;
	case DRM_PANFROST_PARAM_L2_FEATURES:            p->value = chip.l2_features; break;
	case DRM_PANFROST_PARAM_CORE_FEATURES:          p->value = chip.core_features; break;
	case DRM_PANFROST_PARAM_TILER_FEATURES:         p->value = chip.tiler_features; break;
	case DRM_PANFROST_PARAM_MEM_FEATURES:           p->value = chip.mem_features; break;
	case DRM_PANFROST_PARAM_MMU_FEATURES:           p->value = chip.mmu_features; break;
	case DRM_PANFROST_PARAM_THREAD_FEATURES:        p->value = chip.thread_features; break;
	case DRM_PANFROST_PARAM_MAX_THREADS:            p->value = chip.max_threads; break;
	case DRM_PANFROST_PARAM_THREAD_MAX_WORKGROUP_SZ: p->value = chip.max_workgroup; break;
	case DRM_PANFROST_PARAM_THREAD_MAX_BARRIER_SZ:  p->value = chip.max_barrier; break;
	case DRM_PANFROST_PARAM_THREAD_TLS_ALLOC:       p->value = chip.tls_alloc; break;
	case DRM_PANFROST_PARAM_AFBC_FEATURES:          p->value = chip.afbc_features; break;
	case DRM_PANFROST_PARAM_TEXTURE_FEATURES0:
	case DRM_PANFROST_PARAM_TEXTURE_FEATURES1:
	case DRM_PANFROST_PARAM_TEXTURE_FEATURES2:
	case DRM_PANFROST_PARAM_TEXTURE_FEATURES3:
		p->value = chip.texture_features[p->param - DRM_PANFROST_PARAM_TEXTURE_FEATURES0];
		break;
	default:
		return EINVAL;
	}
	return 0;
}

/* ---- memory ------------------------------------------------------------------------------------------------------- */

static struct buffer *
buffer_of(uint32_t handle)
{
	return handle != 0 && handle <= MOST_BUFFERS && buffers[handle].there ? &buffers[handle] : NULL;
}

/* what the kernel gave, into the table; one it has no room for goes back */
static int
buffer_put(const struct hakios_mali_buffer *b, const struct hakios_drm_surface *like)
{
	if (b->handle == 0 || b->handle > MOST_BUFFERS) {
		struct hakios_mali_buffer back = { .handle = b->handle };

		(void)ask(HAKIOS_MALI_FREE, &back, sizeof(back));
		return ENOMEM;
	}
	buffers[b->handle] = (struct buffer){
		.cpu = like == NULL ? (uint8_t *)(uintptr_t)b->memory : NULL, .gpu = b->address, .size = b->size,
		.surface = like != NULL ? like->surface : 0, .there = true,
	};
	if (like != NULL) {
		buffers[b->handle].like = *like;
	}
	return 0;
}

static int
create_bo(struct drm_panfrost_create_bo *c)
{
	struct hakios_mali_buffer b = {
		.kind = HAKIOS_MALI_NEW, .flags = c->flags & PANFROST_BO_NOEXEC ? 0 : HAKIOS_MALI_CODE,
		.size = ((uint64_t)c->size + 16383) & ~16383ull,
	};
	int error;

	if (c->size == 0) {
		return EINVAL;
	}
	if ((error = ask(HAKIOS_MALI_BUFFER, &b, sizeof(b))) != 0) {
		return error;
	}
	pthread_mutex_lock(&lock);
	error = buffer_put(&b, NULL);
	pthread_mutex_unlock(&lock);
	c->handle = b.handle;
	c->offset = b.address;
	return error;
}

/* (the kernel keeps it until the passes given before are over) */
static int
close_bo(uint32_t handle)
{
	struct hakios_mali_buffer b = { .handle = handle };
	bool there;

	pthread_mutex_lock(&lock);
	if ((there = buffer_of(handle) != NULL)) {
		memset(&buffers[handle], 0, sizeof(buffers[handle]));
	}
	pthread_mutex_unlock(&lock);
	return there ? ask(HAKIOS_MALI_FREE, &b, sizeof(b)) : EINVAL;
}

void *
hakios_drm_map(int fd, uint32_t handle, uint64_t size)
{
	struct buffer *b;
	void *cpu;

	(void)fd;
	(void)size;
	pthread_mutex_lock(&lock);
	b = buffer_of(handle);
	cpu = b != NULL ? b->cpu : NULL;
	pthread_mutex_unlock(&lock);
	if (cpu == NULL) {
		errno = ENOSYS;                 /* (a surface: OpenGL draws into it and reads from it, the processor does not) */
		return (void *)-1;
	}
	return cpu;
}

void
hakios_drm_unmap(int fd, uint32_t handle, void *address)
{
	(void)fd;
	(void)handle;
	(void)address;                          /* (the mapping is the buffer's, and goes with it) */
}

/* ---- surfaces ----------------------------------------------------------------------------------------------------- */

int
hakios_drm_surface(int fd, struct hakios_drm_surface *surface)
{
	IOSurfaceRef s = IOSurfaceLookup(surface->surface);

	(void)fd;
	if (s == NULL) {
		return fail(ENOENT);
	}
	surface->handle = 0;
	surface->size = IOSurfaceGetAllocSize(s);
	surface->offset = 0;
	surface->row_bytes = (uint32_t)IOSurfaceGetBytesPerRow(s);
	surface->width = (uint32_t)IOSurfaceGetWidth(s);
	surface->height = (uint32_t)IOSurfaceGetHeight(s);
	surface->pixel_format = IOSurfaceGetPixelFormat(s);
	surface->planes = (uint32_t)IOSurfaceGetPlaneCount(s);
	CFRelease(s);
	return 0;
}

/* a buffer of ours for another part of this program: its handle, with a bit no surface's ID has */
#define LOCAL   0x40000000u

int
drmPrimeHandleToFD(int fd, uint32_t handle, uint32_t flags, int *prime_fd)
{
	(void)fd;
	(void)flags;
	if (handle == 0 || (handle & LOCAL) != 0) {
		return fail(EINVAL);
	}
	*prime_fd = (int)(handle | LOCAL);
	return 0;
}

int
drmPrimeFDToHandle(int fd, int id, uint32_t *handle)
{
	struct hakios_drm_surface like = { .surface = (uint32_t)id };
	struct hakios_mali_buffer b = { .kind = HAKIOS_MALI_SURFACE, .memory = (uint32_t)id };
	int error;

	if (((uint32_t)id & LOCAL) != 0) {
		*handle = (uint32_t)id & ~LOCAL;
		return 0;
	}
	pthread_mutex_lock(&lock);
	for (uint32_t h = 1; id != 0 && h <= MOST_BUFFERS; h++) {       /* (rare: once a surface and import) */
		if (buffers[h].there && buffers[h].surface == (uint32_t)id) {
			*handle = h;
			pthread_mutex_unlock(&lock);
			return 0;
		}
	}
	pthread_mutex_unlock(&lock);
	if (hakios_drm_surface(fd, &like) != 0) {
		return -1;
	}
	if ((error = ask(HAKIOS_MALI_BUFFER, &b, sizeof(b))) == 0) {
		pthread_mutex_lock(&lock);
		error = buffer_put(&b, &like);
		pthread_mutex_unlock(&lock);
		*handle = b.handle;
	}
	return fail(error);
}

/* ---- passes ------------------------------------------------------------------------------------------------------- */

static bool
over(uint64_t pass)
{
	return pass <= __atomic_load_n(&shown->done, __ATOMIC_ACQUIRE);
}

/* until PASS is over, or DEADLINE (os_time_get_nano()'s) is past: ETIMEDOUT. A pass that failed is over too, as on Linux. */
static int
wait_for(uint64_t pass, int64_t deadline)
{
	while (!over(pass)) {
		struct hakios_mali_wait w = { .pass = pass, .result = HAKIOS_MALI_LATE };
		const int64_t left = deadline - (deadline == INT64_MAX ? 0 : os_time_get_nano());
		int error;

		if (left <= 0) {
			return ETIMEDOUT;
		}
		w.microseconds = left >= 1000000000 ? 1000000 : (uint64_t)left / 1000 + 1;
		if ((error = ask(HAKIOS_MALI_WAIT, &w, sizeof(w))) != 0) {
			return error;
		}
		if (w.result != HAKIOS_MALI_LATE) {
			break;
		}
	}
	return 0;
}

static int
submit(struct drm_panfrost_submit *s)
{
	const uint32_t *handles = (const uint32_t *)(uintptr_t)s->bo_handles;
	const uint32_t *in = (const uint32_t *)(uintptr_t)s->in_syncs;
	const unsigned chain = s->requirements & PANFROST_JD_REQ_FS ? HAKIOS_MALI_FRAGMENT : HAKIOS_MALI_VERTEX;
	uint32_t few[64], *surfaces = few;
	struct hakios_mali_give g = { 0 };
	uint64_t after = 0, failed;
	int error = 0;

	if (s->jc == 0) {
		return EINVAL;
	}
	pthread_mutex_lock(&give_lock);
	pthread_mutex_lock(&lock);
	for (uint32_t i = 0; i < s->in_sync_count; i++) {
		if (in[i] == 0 || in[i] > MOST_FENCES || !fences[in[i]].there) {
			error = EINVAL;
		} else if (fences[in[i]].pass > after) {
			after = fences[in[i]].pass;
		}
	}
	for (uint32_t i = 0; error == 0 && i < s->bo_handle_count; i++) {
		const struct buffer *b = buffer_of(handles[i]);

		if (b == NULL) {
			error = ENOENT;
			break;
		}
		after = b->last > after ? b->last : after;
		if (b->surface != 0) {
			if (g.count == sizeof(few) / sizeof(few[0]) && surfaces == few) {
				if ((surfaces = malloc(s->bo_handle_count * sizeof(*surfaces))) == NULL) {
					surfaces = few;
					error = ENOMEM;
					break;
				}
				memcpy(surfaces, few, sizeof(few));
			}
			surfaces[g.count++] = handles[i] | (chain == HAKIOS_MALI_FRAGMENT ? HAKIOS_MALI_DRAWN : 0);
		}
	}
	pthread_mutex_unlock(&lock);
	if (error == 0) {
		g.pass.chain[chain] = s->jc;
		g.pass.after[chain] = after;
		g.surfaces = (uintptr_t)surfaces;
#if defined(__aarch64__)
		__asm__ volatile ("dsb sy" ::: "memory");       /* what the program wrote is in memory, not on the way there */
#endif
		error = ask(HAKIOS_MALI_GIVE, &g, sizeof(g));   /* (waits while the GPU has all it takes) */
	}
	if (error == 0) {
		pthread_mutex_lock(&lock);
		given = g.number;
		for (uint32_t i = 0; i < s->bo_handle_count; i++) {
			buffers[handles[i]].last = given;
		}
		if (s->out_sync != 0 && s->out_sync <= MOST_FENCES && fences[s->out_sync].there) {
			fences[s->out_sync].pass = given;
		}
		pthread_mutex_unlock(&lock);
	}
	if ((failed = shown->failed) != failed_said) {
		failed_said = failed;
		if (faults++ < 8) {
			fprintf(stderr, "OpenGL: the GPU failed at pass %llu (now at %llu)\n", (unsigned long long)failed,
			    (unsigned long long)given);
		}
	}
	pthread_mutex_unlock(&give_lock);
	if (surfaces != few) {
		free(surfaces);
	}
	return error;
}

static int
wait_bo(const struct drm_panfrost_wait_bo *w)
{
	const struct buffer *b;
	uint64_t last;

	pthread_mutex_lock(&lock);
	b = buffer_of(w->handle);
	last = b != NULL ? b->last : 0;
	pthread_mutex_unlock(&lock);
	return b == NULL ? EINVAL : wait_for(last, w->timeout_ns);
}

static int
request(unsigned number, void *arg)
{
	struct buffer *b;

	switch (number) {
	case DRM_COMMAND_BASE + DRM_PANFROST_SUBMIT:
		return submit(arg);
	case DRM_COMMAND_BASE + DRM_PANFROST_WAIT_BO:
		return wait_bo(arg);
	case DRM_COMMAND_BASE + DRM_PANFROST_CREATE_BO:
		return create_bo(arg);
	case DRM_COMMAND_BASE + DRM_PANFROST_MMAP_BO:
		((struct drm_panfrost_mmap_bo *)arg)->offset = 0;       /* (hakios_drm_map() knows by the handle) */
		return 0;
	case DRM_COMMAND_BASE + DRM_PANFROST_GET_PARAM:
		return get_param(arg);
	case DRM_COMMAND_BASE + DRM_PANFROST_GET_BO_OFFSET:
		pthread_mutex_lock(&lock);
		if ((b = buffer_of(((struct drm_panfrost_get_bo_offset *)arg)->handle)) != NULL) {
			((struct drm_panfrost_get_bo_offset *)arg)->offset = b->gpu;
		}
		pthread_mutex_unlock(&lock);
		return b != NULL ? 0 : ENOENT;
	case DRM_COMMAND_BASE + DRM_PANFROST_MADVISE:
		((struct drm_panfrost_madvise *)arg)->retained = 1;     /* (nothing is taken away here) */
		return 0;
	case DRM_IOCTL_GEM_CLOSE & 0xff:
		return close_bo(((struct drm_gem_close *)arg)->handle);
	default:
		return ENOSYS;
	}
}

int
drmIoctl(int fd, unsigned long code, void *arg)
{
	(void)fd;
	return fail(request((unsigned)(code & 0xff), arg));
}

int
drmCommandWrite(int fd, unsigned long index, const void *data, unsigned long size)
{
	(void)fd;
	(void)size;
	return -request((unsigned)(DRM_COMMAND_BASE + index), (void *)(uintptr_t)data);
}

int
drmCommandWriteRead(int fd, unsigned long index, void *data, unsigned long size)
{
	(void)fd;
	(void)size;
	return -request((unsigned)(DRM_COMMAND_BASE + index), data);
}

int
drmCloseBufferHandle(int fd, uint32_t handle)
{
	(void)fd;
	return fail(close_bo(handle));
}

/* passes given, passes that failed (as far as was looked), 0, passes over: for a test */
int
hakios_drm_counts(uint64_t counts[4])
{
	if (shown == NULL) {
		return fail(ENXIO);
	}
	counts[0] = given;
	counts[1] = faults + (shown->failed != failed_said);
	counts[2] = 0;
	counts[3] = shown->done;
	return 0;
}

/* ---- fences ------------------------------------------------------------------------------------------------------- */

/* (a fence of no pass is over, as one made signalled is; nobody here waits for one before its work is given) */
int
drmSyncobjCreate(int fd, uint32_t flags, uint32_t *handle)
{
	int error = ENOMEM;

	(void)fd;
	(void)flags;
	pthread_mutex_lock(&lock);
	for (uint32_t i = 1; i <= MOST_FENCES; i++) {
		if (!fences[i].there) {
			fences[i].there = true;
			fences[i].pass = 0;
			*handle = i;
			error = 0;
			break;
		}
	}
	pthread_mutex_unlock(&lock);
	return fail(error);
}

/* DO each fence of HANDLES; EINVAL when one is none */
static int
fence_each(const uint32_t *handles, uint32_t count, bool there)
{
	int error = 0;

	pthread_mutex_lock(&lock);
	for (uint32_t i = 0; i < count; i++) {
		if (handles[i] == 0 || handles[i] > MOST_FENCES || !fences[handles[i]].there) {
			error = EINVAL;
		} else {
			fences[handles[i]].pass = 0;
			fences[handles[i]].there = there;
		}
	}
	pthread_mutex_unlock(&lock);
	return fail(error);
}

int
drmSyncobjDestroy(int fd, uint32_t handle)
{
	(void)fd;
	return fence_each(&handle, 1, false);
}

int
drmSyncobjReset(int fd, const uint32_t *handles, uint32_t count)
{
	(void)fd;
	return fence_each(handles, count, true);
}

int
drmSyncobjSignal(int fd, const uint32_t *handles, uint32_t count)
{
	(void)fd;
	return fence_each(handles, count, true);
}

static int
fence_pass(uint32_t handle, uint64_t *pass)
{
	const bool there = handle != 0 && handle <= MOST_FENCES && fences[handle].there;

	*pass = there ? fences[handle].pass : 0;
	return there ? 0 : EINVAL;
}

int
drmSyncobjWait(int fd, uint32_t *handles, unsigned count, int64_t timeout_nsec, unsigned flags, uint32_t *first_signaled)
{
	uint64_t want = flags & DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL ? 0 : UINT64_MAX;
	uint32_t first = 0;
	int error = 0;

	(void)fd;
	pthread_mutex_lock(&lock);
	for (unsigned i = 0; error == 0 && i < count; i++) {
		uint64_t pass;

		error = fence_pass(handles[i], &pass);
		if (flags & DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL ? pass > want : pass < want) {      /* (they end in order) */
			want = pass;
			first = i;
		}
	}
	pthread_mutex_unlock(&lock);
	if (error == 0 && count != 0) {
		error = wait_for(want, timeout_nsec);
	}
	if (error == 0 && first_signaled != NULL) {
		*first_signaled = first;
	}
	return fail(error);
}

/* A sync file is a descriptor of /dev/null, with its fence kept beside it: nobody outside this program is handed one. */
int
drmSyncobjExportSyncFile(int fd, uint32_t handle, int *sync_file_fd)
{
	uint64_t pass;
	int error, file;

	(void)fd;
	pthread_mutex_lock(&lock);
	error = fence_pass(handle, &pass);
	pthread_mutex_unlock(&lock);
	if (error != 0) {
		return fail(error);
	}
	if ((file = open("/dev/null", O_RDWR | O_CLOEXEC)) < 0) {
		return -1;
	}
	if (file >= MOST_FILES) {
		(void)wait_for(pass, INT64_MAX);        /* (no place to keep it: then it is over) */
	} else {
		__atomic_store_n(&file_fence[file], pass, __ATOMIC_RELEASE);
	}
	*sync_file_fd = file;
	return 0;
}

int
drmSyncobjImportSyncFile(int fd, uint32_t handle, int sync_file_fd)
{
	uint64_t pass;
	int error;

	(void)fd;
	pthread_mutex_lock(&lock);
	if ((error = fence_pass(handle, &pass)) == 0) {
		fences[handle].pass = sync_file_fd >= 0 && sync_file_fd < MOST_FILES ?
		    __atomic_load_n(&file_fence[sync_file_fd], __ATOMIC_ACQUIRE) : 0;
	}
	pthread_mutex_unlock(&lock);
	return fail(error);
}

int
drmSyncobjHandleToFD(int fd, uint32_t handle, int *obj_fd)
{
	return drmSyncobjExportSyncFile(fd, handle, obj_fd);
}

int
drmSyncobjFDToHandle(int fd, int obj_fd, uint32_t *handle)
{
	return drmSyncobjCreate(fd, 0, handle) != 0 ? -1 : drmSyncobjImportSyncFile(fd, *handle, obj_fd);
}

/* (timelines are for the GPUs Mesa drives through panthor, newer than this one) */
int
drmSyncobjTimelineWait(int fd, uint32_t *handles, uint64_t *points, unsigned count, int64_t timeout_nsec, unsigned flags,
    uint32_t *first_signaled)
{
	(void)fd; (void)handles; (void)points; (void)count; (void)timeout_nsec; (void)flags; (void)first_signaled;
	return fail(ENOSYS);
}

int
drmSyncobjTransfer(int fd, uint32_t dst_handle, uint64_t dst_point, uint32_t src_handle, uint64_t src_point, uint32_t flags)
{
	(void)fd; (void)dst_handle; (void)dst_point; (void)src_handle; (void)src_point; (void)flags;
	return fail(ENOSYS);
}
