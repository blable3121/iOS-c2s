/* SPDX-License-Identifier: MIT */
/*
 * Mesa's stand-in for libdrm (../mesa/hakios-drm/hakios_drm.c, included here) against a kernel of this test's: what each of
 * Panfrost's requests becomes, which passes wait for which, and what a wait and a fence say. external/osmesa/test/run.sh.
 */
#define HAKIOS_DRM_TEST 1
#include "../mesa/hakios-drm/hakios_drm.c"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

/* the kernel's half */
static struct hakios_mali_shown page;
static struct hakios_mali_give last;
static uint32_t last_surfaces[256], last_flags, frees, next_handle, waits;
static uint64_t next_pass;
static char memory[16384];
struct test_surface { uint32_t id, planes; } surface_ = { 7, 0 };
static int64_t now_ns;

int64_t os_time_get_nano(void) { return now_ns; }
io_service_t IOServiceGetMatchingService(int p, const char *n) { (void)p; return strcmp(n, "HakiosMali") == 0; }
int IOServiceOpen(io_service_t s, int t, uint32_t k, io_connect_t *c) { (void)s; (void)t; (void)k; *c = 5; return 0; }
int IOServiceClose(io_connect_t c) { (void)c; return 0; }
int IOObjectRelease(uint32_t o) { (void)o; return 0; }
IOSurfaceRef IOSurfaceLookup(uint32_t id) { return id == surface_.id ? &surface_ : NULL; }
size_t IOSurfaceGetAllocSize(IOSurfaceRef s) { (void)s; return 64 * 256; }
size_t IOSurfaceGetBytesPerRow(IOSurfaceRef s) { (void)s; return 256; }
size_t IOSurfaceGetWidth(IOSurfaceRef s) { (void)s; return 64; }
size_t IOSurfaceGetHeight(IOSurfaceRef s) { (void)s; return 64; }
uint32_t IOSurfaceGetPixelFormat(IOSurfaceRef s) { (void)s; return 0x42475241; }
size_t IOSurfaceGetPlaneCount(IOSurfaceRef s) { return s->planes; }
void CFRelease(IOSurfaceRef s) { (void)s; }

unsigned
IOConnectCallStructMethod(io_connect_t c, uint32_t what, const void *in, size_t n, void *out, size_t *back)
{
	(void)c;
	if (what == HAKIOS_MALI_OPEN) {
		struct hakios_mali_open *o = out;

		CHECK(in == NULL && n == 0 && *back == sizeof(*o));
		o->shown = (uintptr_t)&page;
		o->info.gpu_id = 0x90800011;
		o->info.shader_present = 0x7f0f;
	} else if (what == HAKIOS_MALI_BUFFER) {
		struct hakios_mali_buffer *b = out;

		last_flags = b->flags;
		b->handle = ++next_handle;
		b->address = 0x4000000ull + 0x100000ull * b->handle;
		if (b->kind == HAKIOS_MALI_NEW) {
			CHECK(b->size != 0 && (b->size & 16383) == 0);
			b->memory = (uintptr_t)memory;
		} else {
			CHECK(b->kind == HAKIOS_MALI_SURFACE && b->memory == surface_.id);
			b->size = 64 * 256;
		}
	} else if (what == HAKIOS_MALI_FREE) {
		frees++;
	} else if (what == HAKIOS_MALI_GIVE) {
		struct hakios_mali_give *g = out;

		last = *g;
		if (g->count != 0) {
			memcpy(last_surfaces, (void *)(uintptr_t)g->surfaces, g->count * 4);
		}
		g->number = ++next_pass;
	} else if (what == HAKIOS_MALI_WAIT) {
		struct hakios_mali_wait *w = out;

		waits++;
		now_ns += (int64_t)w->microseconds * 1000;      /* (nothing gets done while this kernel is waited for) */
		w->result = w->pass <= page.done ? HAKIOS_MALI_DONE : HAKIOS_MALI_LATE;
	} else {
		return kIOReturnBadArgument;
	}
	return 0;
}

static uint32_t
bo(uint32_t size, uint32_t flags)
{
	struct drm_panfrost_create_bo c = { .size = size, .flags = flags };

	CHECK(drmIoctl(3, DRM_IOCTL_PANFROST_CREATE_BO, &c) == 0);
	CHECK(c.offset == buffers[c.handle].gpu);
	return c.handle;
}

static int
job(uint64_t jc, uint32_t requirements, const uint32_t *handles, uint32_t count, uint32_t in, uint32_t out)
{
	struct drm_panfrost_submit s = { .jc = jc, .in_syncs = (uintptr_t)&in, .in_sync_count = in != 0, .out_sync = out,
		.bo_handles = (uintptr_t)handles, .bo_handle_count = count, .requirements = requirements };

	return drmIoctl(3, DRM_IOCTL_PANFROST_SUBMIT, &s);
}

int
main(void)
{
	struct drm_panfrost_get_param p = { .param = DRM_PANFROST_PARAM_GPU_PROD_ID };
	struct drm_panfrost_wait_bo w = { 0 };
	uint32_t a, b, c, s, fence, other, first, set[200];
	int fd = drmOpenWithType("panfrost", NULL, DRM_NODE_RENDER), prime;
	drmVersionPtr v = drmGetVersion(fd);

	CHECK(fd >= 0 && drmOpenWithType("msm", NULL, DRM_NODE_RENDER) < 0);
	CHECK(v->version_major == 1 && v->version_minor == 2 && strcmp(v->name, "panfrost") == 0);
	drmFreeVersion(v);
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_GET_PARAM, &p) == 0 && p.value == 0x9080);
	p.param = DRM_PANFROST_PARAM_GPU_REVISION;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_GET_PARAM, &p) == 0 && p.value == 0x11);
	p.param = 999;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_GET_PARAM, &p) == -1 && errno == EINVAL);

	/* memory: code only where the program did not say "no exec" */
	a = bo(4096, PANFROST_BO_NOEXEC);
	CHECK(last_flags == 0);
	b = bo(16385, 0);
	CHECK(last_flags == HAKIOS_MALI_CODE && buffers[b].size == 32768);
	c = bo(4096, PANFROST_BO_NOEXEC | PANFROST_BO_HEAP);
	CHECK(hakios_drm_map(fd, a, 4096) == memory && hakios_drm_map(fd, 999, 1) == (void *)-1);

	/* a pass waits for the last one of any buffer it uses, and for the fence it names; else for none */
	CHECK(drmSyncobjCreate(fd, DRM_SYNCOBJ_CREATE_SIGNALED, &fence) == 0 && drmSyncobjCreate(fd, 0, &other) == 0);
	CHECK(job(0x1000, 0, &a, 1, 0, fence) == 0 && last.pass.chain[HAKIOS_MALI_VERTEX] == 0x1000 &&
	    last.pass.chain[HAKIOS_MALI_FRAGMENT] == 0 && last.pass.after[HAKIOS_MALI_VERTEX] == 0);
	CHECK(job(0x2000, 0, &b, 1, 0, 0) == 0 && last.pass.after[HAKIOS_MALI_VERTEX] == 0);
	CHECK(job(0x3000, PANFROST_JD_REQ_FS, &a, 1, 0, other) == 0 && last.pass.chain[HAKIOS_MALI_FRAGMENT] == 0x3000 &&
	    last.pass.after[HAKIOS_MALI_FRAGMENT] == 1);
	CHECK(job(0x4000, 0, &c, 1, other, 0) == 0 && last.pass.after[HAKIOS_MALI_VERTEX] == 3);
	CHECK(job(0, 0, &c, 1, 0, 0) == -1 && errno == EINVAL);
	other += 50;
	CHECK(job(0x5000, 0, &c, 1, other, 0) == -1 && errno == EINVAL && next_pass == 4);
	other -= 50;

	/* waits: looked at first, asked for after; late is ETIMEDOUT; a deadline gone by asks nobody */
	page.done = 1;
	w.handle = a;
	w.timeout_ns = 0;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_WAIT_BO, &w) == -1 && errno == ETIMEDOUT && waits == 0);
	w.timeout_ns = now_ns + 5000000;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_WAIT_BO, &w) == -1 && errno == ETIMEDOUT && waits != 0);
	page.done = 3;
	waits = 0;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_WAIT_BO, &w) == 0 && waits == 0);
	w.handle = 999;
	CHECK(drmIoctl(fd, DRM_IOCTL_PANFROST_WAIT_BO, &w) == -1 && errno == EINVAL);

	/* fences: all, any, and through a sync file */
	set[0] = fence;
	set[1] = other;
	page.done = 1;
	CHECK(drmSyncobjWait(fd, set, 2, 0, 0, &first) == 0 && first == 0);
	CHECK(drmSyncobjWait(fd, set, 2, 0, DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL, NULL) == -1 && errno == ETIMEDOUT);
	CHECK(drmSyncobjExportSyncFile(fd, other, &prime) == 0 && drmSyncobjImportSyncFile(fd, fence, prime) == 0);
	CHECK(drmSyncobjWait(fd, set, 1, 0, 0, NULL) == -1);
	close(prime);
	CHECK(drmSyncobjReset(fd, set, 1) == 0 && drmSyncobjWait(fd, set, 1, 0, 0, NULL) == 0);
	CHECK(drmSyncobjDestroy(fd, fence) == 0 && drmSyncobjDestroy(fd, fence) == -1);

	/* a surface: one buffer however often it comes in, named with the pass, and as drawn into only by a fragment one */
	CHECK(drmPrimeFDToHandle(fd, 7, &s) == 0 && drmPrimeFDToHandle(fd, 7, &first) == 0 && first == s);
	CHECK(drmPrimeFDToHandle(fd, 8, &first) == -1);
	CHECK(hakios_drm_map(fd, s, 1) == (void *)-1);
	set[0] = a;
	set[1] = s;
	CHECK(job(0x6000, 0, set, 2, 0, 0) == 0 && last.count == 1 && last_surfaces[0] == s);
	CHECK(job(0x7000, PANFROST_JD_REQ_FS, set, 2, 0, 0) == 0 && last.count == 1 && last_surfaces[0] == (s | HAKIOS_MALI_DRAWN));
	for (unsigned i = 0; i < 200; i++) {            /* (more of them than the pass's own list holds) */
		set[i] = s;
	}
	CHECK(job(0x8000, PANFROST_JD_REQ_FS, set, 200, 0, 0) == 0 && last.count == 200 && last_surfaces[199] == (s | HAKIOS_MALI_DRAWN));
	CHECK(drmPrimeHandleToFD(fd, a, 0, &prime) == 0 && drmPrimeFDToHandle(fd, prime, &first) == 0 && first == a);

	/* gone: given back once, and no pass takes it */
	CHECK(drmCloseBufferHandle(fd, a) == 0 && frees == 1 && drmCloseBufferHandle(fd, a) == -1 && frees == 1);
	CHECK(job(0x9000, 0, &a, 1, 0, 0) == -1 && errno == ENOENT);
	printf("hakios_drm_test: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
