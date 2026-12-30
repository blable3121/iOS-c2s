/* What part of a layer has pixels (MM_CONTENT_BOUNDS, on unless 0).
 *
 * Core Animation draws a glass icon in a private layer the size of the screen: cleared to nothing, three icon-sized
 * draws (or none at all), and then the whole layer copied over the drawable, once an icon. Measured on the Note20
 * (828x1792, glass icons, a swipe): 41-48 full-screen passes of the 57-64 in a frame, 20-36 ms of GPU. Nearly every
 * pixel of them copies "nothing" over what is there, which changes no bit of it.
 *
 * So objects.c remembers, inside one command buffer, the rectangle outside which a cleared layer is all zero (the
 * bounds of its draws), and limits the scissor of a draw that only copies the layer (premultiplied source-over: a zero
 * texel leaves the target as it was) to where that rectangle lands. A pass that keeps what it does not draw runs only
 * the tiles its draws can reach. The picture is the same to the bit; every step that is not certain keeps the full
 * rectangle.
 *
 * This file is the arithmetic, apart from the driver so that tests/test_content.c can try it against a rasterizer. */
#ifndef MM_CONTENT_H
#define MM_CONTENT_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

struct mm_box {
   int32_t x0, y0, x1, y1; /* x1, y1 exclusive; empty when x0 >= x1 or y0 >= y1 */
};

#define MM_BOX_MAX_VERTICES 2048u

static inline bool
mm_box_empty(struct mm_box b)
{
   return b.x0 >= b.x1 || b.y0 >= b.y1;
}

static inline struct mm_box
mm_box_and(struct mm_box a, struct mm_box b)
{
   struct mm_box r = {a.x0 > b.x0 ? a.x0 : b.x0, a.y0 > b.y0 ? a.y0 : b.y0, a.x1 < b.x1 ? a.x1 : b.x1,
                      a.y1 < b.y1 ? a.y1 : b.y1};
   return mm_box_empty(r) ? (struct mm_box){0, 0, 0, 0} : r;
}

static inline struct mm_box
mm_box_or(struct mm_box a, struct mm_box b)
{
   if (mm_box_empty(a))
      return mm_box_empty(b) ? (struct mm_box){0, 0, 0, 0} : b;
   if (mm_box_empty(b))
      return a;
   return (struct mm_box){a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1,
                          a.y1 > b.y1 ? a.y1 : b.y1};
}

/* A draw as Core Animation's vertex functions read it: position = mvp (columns) * the float4 at `position`; the
 * texture coordinate = the float2 at `uv` * tm.xy + tm.zw */
struct mm_box_draw {
   const uint8_t *vertices;
   uint64_t size;
   uint32_t stride, position, uv;
   const void *indices; /* NULL: vertices first, first + 1, ... */
   uint32_t index_size, first, count;
   int32_t base_vertex;
   bool strip;
   const float *mvp, *tm;  /* 16 floats, 4 floats: not aligned */
   double viewport[4];     /* x, y, width, height in pixels */
};

/* Vertex I of the draw: 1 read, 0 a strip's restart, -1 not certain */
static inline int
mm_box_vertex(const struct mm_box_draw *d, uint32_t i, double *x, double *y, double *w, double *u, double *v)
{
   int64_t n;
   if (d->indices) {
      uint32_t k;
      if (d->index_size == 2) {
         uint16_t s;
         memcpy(&s, (const uint8_t *)d->indices + 2ull * i, 2);
         if (d->strip && s == 0xffff)
            return 0;
         k = s;
      } else {
         memcpy(&k, (const uint8_t *)d->indices + 4ull * i, 4);
         if (d->strip && k == 0xffffffffu)
            return 0;
      }
      n = (int64_t)k + d->base_vertex;
   } else {
      n = (int64_t)d->first + i;
   }
   const uint64_t last = (d->uv > d->position + 8u ? d->uv + 8u : d->position + 16u);
   if (n < 0 || (uint64_t)n * d->stride + last > d->size)
      return -1;
   const uint8_t *at = d->vertices + (uint64_t)n * d->stride;
   float p[4], m[16];
   memcpy(p, at + d->position, sizeof(p));
   memcpy(m, d->mvp, sizeof(m));
   double c[4];
   for (unsigned r = 0; r < 4; r++)
      c[r] = (double)m[r] * p[0] + (double)m[4 + r] * p[1] + (double)m[8 + r] * p[2] + (double)m[12 + r] * p[3];
   if (!(c[3] > 1e-6) || !isfinite(c[0]) || !isfinite(c[1]) || !isfinite(c[3]))
      return -1; /* behind the eye, or no number: its triangle reaches anywhere */
   *w = c[3];
   *x = d->viewport[0] + (c[0] / c[3] + 1.0) * 0.5 * d->viewport[2];
   *y = d->viewport[1] + (1.0 - c[1] / c[3]) * 0.5 * d->viewport[3];
   if (!(fabs(*x) < 1e6) || !(fabs(*y) < 1e6))
      return -1;
   if (u) {
      float t[2], tm[4];
      memcpy(t, at + d->uv, sizeof(t));
      memcpy(tm, d->tm, sizeof(tm));
      *u = (double)t[0] * tm[0] + tm[2];
      *v = (double)t[1] * tm[1] + tm[3];
      if (!(fabs(*u) < 1e7) || !(fabs(*v) < 1e7))
         return -1;
   }
   return 1;
}

/* Every pixel the triangles can cover, one pixel wider; false: not certain */
static inline bool
mm_box_of_draw(const struct mm_box_draw *d, struct mm_box *out)
{
   if (!d->vertices || !d->mvp || !d->count || d->count > MM_BOX_MAX_VERTICES || !d->stride)
      return false;
   double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
   for (uint32_t i = 0; i < d->count; i++) {
      double x, y, w;
      const int r = mm_box_vertex(d, i, &x, &y, &w, NULL, NULL);
      if (r < 0)
         return false;
      if (!r)
         continue;
      x0 = fmin(x0, x), y0 = fmin(y0, y), x1 = fmax(x1, x), y1 = fmax(y1, y);
   }
   if (x0 > x1) {
      *out = (struct mm_box){0, 0, 0, 0};
      return true;
   }
   *out = (struct mm_box){(int32_t)floor(x0) - 1, (int32_t)floor(y0) - 1, (int32_t)ceil(x1) + 1, (int32_t)ceil(y1) + 1};
   return true;
}

/* t = a * p + b through the vertices that lie farthest apart in p; false when p hardly varies or t does not */
struct mm_box_axis {
   double p0, t0, p1, t1;
};

static inline void
mm_box_axis_add(struct mm_box_axis *k, double p, double t)
{
   if (p < k->p0)
      k->p0 = p, k->t0 = t;
   if (p > k->p1)
      k->p1 = p, k->t1 = t;
}

static inline bool
mm_box_axis_line(const struct mm_box_axis *k, double *a, double *b)
{
   if (!(k->p1 - k->p0 > 0.5))
      return false;
   *a = (k->t1 - k->t0) / (k->p1 - k->p0);
   *b = k->t0 - *a * k->p0;
   return fabs(*a) > 1.0 / 64.0 && fabs(*a) < 64.0;
}

/* The pixels p whose sample at t = a * p + b can meet a texel of [c0, c1) of a texture `size` texels wide, its edge
 * texels repeated outside (clamp to edge) */
static inline void
mm_box_axis_map(double a, double b, int32_t c0, int32_t c1, int32_t size, int32_t *p0, int32_t *p1)
{
   const double far = 1e6;
   const double pad = 2.0 + fabs(a); /* linear filtering's half texel, a wide (minified) footprint, and rounding */
   double lo = c0 - pad <= 0 ? (a > 0 ? -far : far) : (c0 - pad - b) / a;
   double hi = c1 + pad >= size ? (a > 0 ? far : -far) : (c1 + pad - b) / a;
   *p0 = (int32_t)floor(fmax(fmin(lo, hi), -far)) - 1;
   *p1 = (int32_t)ceil(fmin(fmax(lo, hi), far)) + 1;
}

/* A draw that copies a texture of w x h texels, all zero outside CONTENT: the pixels it can change. Only for a copy
 * straight along the axes, with no perspective. NORMALIZED: the coordinates run 0..1. false: not certain. */
static inline bool
mm_box_of_copy(const struct mm_box_draw *d, bool normalized, uint32_t w, uint32_t h, struct mm_box content,
               struct mm_box *out)
{
   if (!d->vertices || !d->mvp || !d->tm || !d->count || d->count > MM_BOX_MAX_VERTICES || !d->stride)
      return false;
   if (mm_box_empty(content)) {
      *out = (struct mm_box){0, 0, 0, 0};
      return true;
   }
   const double su = normalized ? w : 1.0, sv = normalized ? h : 1.0;
   struct mm_box_axis ax = {1e9, 0, -1e9, 0}, ay = {1e9, 0, -1e9, 0};
   double w0 = 0;
   for (uint32_t i = 0; i < d->count; i++) {
      double x, y, cw, u, v;
      const int r = mm_box_vertex(d, i, &x, &y, &cw, &u, &v);
      if (r < 0)
         return false;
      if (!r)
         continue;
      if (w0 == 0)
         w0 = cw;
      if (fabs(cw - w0) > 1e-5 * w0)
         return false;
      mm_box_axis_add(&ax, x, u * su);
      mm_box_axis_add(&ay, y, v * sv);
   }
   double a, b, c, e;
   if (w0 == 0 || !mm_box_axis_line(&ax, &a, &b) || !mm_box_axis_line(&ay, &c, &e))
      return false;
   for (uint32_t i = 0; i < d->count; i++) { /* every vertex on the same two lines: so is every pixel between them */
      double x, y, cw, u, v;
      if (mm_box_vertex(d, i, &x, &y, &cw, &u, &v) == 1 &&
          (fabs(a * x + b - u * su) > 0.125 || fabs(c * y + e - v * sv) > 0.125))
         return false;
   }
   mm_box_axis_map(a, b, content.x0, content.x1, (int32_t)w, &out->x0, &out->x1);
   mm_box_axis_map(c, e, content.y0, content.y1, (int32_t)h, &out->y0, &out->y1);
   return true;
}

#endif
