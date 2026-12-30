/* SPDX-License-Identifier: MIT */
/* What hakios_drm.c takes of IOKit and IOSurface, for the test on a PC: the kernel's half is in hakios_drm_test.c. */
#ifndef HAKIOS_DRM_TEST_H
#define HAKIOS_DRM_TEST_H
#include <stddef.h>
#include <stdint.h>

typedef uint32_t io_connect_t, io_service_t;
typedef struct test_surface *IOSurfaceRef;
#define kIOReturnNoMemory       0xe00002bdu
#define kIOReturnBadArgument    0xe00002c2u
#define kIOReturnNoSpace        0xe00002dbu
#define mach_task_self()        0
#define IOServiceMatching(name) (name)
io_service_t IOServiceGetMatchingService(int port, const char *name);
int IOServiceOpen(io_service_t service, int task, uint32_t type, io_connect_t *connect);
int IOServiceClose(io_connect_t connect);
int IOObjectRelease(uint32_t object);
unsigned IOConnectCallStructMethod(io_connect_t connect, uint32_t selector, const void *in, size_t in_size, void *out,
    size_t *out_size);
IOSurfaceRef IOSurfaceLookup(uint32_t id);
size_t IOSurfaceGetAllocSize(IOSurfaceRef s);
size_t IOSurfaceGetBytesPerRow(IOSurfaceRef s);
size_t IOSurfaceGetWidth(IOSurfaceRef s);
size_t IOSurfaceGetHeight(IOSurfaceRef s);
uint32_t IOSurfaceGetPixelFormat(IOSurfaceRef s);
size_t IOSurfaceGetPlaneCount(IOSurfaceRef s);
void CFRelease(IOSurfaceRef s);
#endif
