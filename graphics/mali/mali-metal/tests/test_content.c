/* What part of a layer has pixels (MM_CONTENT_BOUNDS, src/content.h): Core Animation's glass icons are drawn in a layer
 * the size of the screen, which is then copied whole over the drawable. The arithmetic is tried against a rasterizer and
 * a bilinear sampler written here, pixel by pixel; the driver's passes on the fake GPU, on and off. */
#include "mm_test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "content.h"
#include "mm_tri_air.h"
#include "mmd_abi.h"

/* ---- the arithmetic ---- */

static uint32_t ct_seed = 12345;
static double
ct_rnd(double lo, double hi)
{
   ct_seed = ct_seed * 1664525u + 1013904223u;
   return lo + (hi - lo) * ((ct_seed >> 8) / 16777216.0);
}

struct ct_vertex {
   float p[4], uv[2], uv1[2], color[4];
};

enum { CT_W = 96, CT_H = 72 };

/* can the sample at t (texels) meet a texel of [c0, c1) of a texture n wide, clamped to its edge? */
static bool
ct_meets(double t, int c0, int c1, int n)
{
   const int a = (int)floor(t - 0.5), at[2] = {a, a + 1};
   for (unsigned i = 0; i < 2; i++) {
      const int k = at[i] < 0 ? 0 : at[i] >= n ? n - 1 : at[i];
      if (k >= c0 && k < c1)
         return true;
   }
   return false;
}

static void
ct_math(void)
{
   unsigned copies = 0, wrong = 0, tight_wrong = 0, wrong_bounds = 0, refused = 0;
   double small = 0;
   for (unsigned n = 0; n < 4000; n++) {
      const int tw = (int)ct_rnd(8, 120), th = (int)ct_rnd(8, 120);
      const bool normalized = n & 1, strip = n & 2, indexed = n & 4, same_size = n % 3 == 0;
      double x0 = same_size ? 0 : floor(ct_rnd(-20, 60) * 8) / 8, y0 = same_size ? 0 : floor(ct_rnd(-20, 40) * 8) / 8;
      double x1 = same_size ? tw : x0 + ct_rnd(4, 100), y1 = same_size ? th : y0 + ct_rnd(4, 90);
      double u0 = same_size ? 0 : ct_rnd(-4, tw / 2.0), u1 = same_size ? tw : ct_rnd(tw / 2.0 + 1, tw + 4);
      double v0 = same_size ? 0 : ct_rnd(-4, th / 2.0), v1 = same_size ? th : ct_rnd(th / 2.0 + 1, th + 4);
      if (n % 5 == 1) {
         const double s = u0;
         u0 = u1, u1 = s;
      }
      if (n % 7 == 1) {
         const double s = v0;
         v0 = v1, v1 = s;
      }
      struct ct_vertex q[8];
      memset(q, 0, sizeof(q));
      const double cx[4] = {x0, x1, x0, x1}, cy[4] = {y0, y0, y1, y1}, cu[4] = {u0, u1, u0, u1}, cv[4] = {v0, v0, v1, v1};
      static const uint16_t list[6] = {0, 1, 2, 2, 1, 3}, str[5] = {0, 1, 2, 3, 0xffff};
      const double w = n % 11 == 3 ? 2.0 : 1.0;
      for (unsigned i = 0; i < 6; i++) {
         const unsigned k = indexed ? i & 3 : strip ? i & 3 : list[i];
         q[i] = (struct ct_vertex){.p = {(float)cx[k], (float)cy[k], 0, 1}, .uv = {(float)cu[k], (float)cv[k]}};
      }
      /* pixels to clip space, y up; all of it times w */
      const float m[16] = {(float)(2.0 / CT_W * w), 0, 0, 0, 0, (float)(-2.0 / CT_H * w), 0, 0, 0, 0, 1, 0,
                           (float)(-w), (float)w, 0, (float)w};
      const float tm[4] = {normalized ? 1.0f / tw : 1, normalized ? 1.0f / th : 1, 0, 0};
      const struct mm_box_draw d = {
         .vertices = (const uint8_t *)q, .size = sizeof(q), .stride = sizeof(q[0]), .position = 0, .uv = 16,
         .indices = indexed ? (strip ? (const void *)str : (const void *)list) : NULL, .index_size = indexed ? 2 : 0,
         .count = indexed && strip ? 5 : strip ? 4 : 6, .strip = strip, .mvp = m, .tm = tm, .viewport = {0, 0, CT_W, CT_H}};
      struct mm_box c = {(int)ct_rnd(0, tw), (int)ct_rnd(0, th), 0, 0}, out, all;
      c.x1 = c.x0 + 1 + (int)ct_rnd(0, tw / 3.0), c.y1 = c.y0 + 1 + (int)ct_rnd(0, th / 3.0);
      c.x1 = c.x1 > tw ? tw : c.x1, c.y1 = c.y1 > th ? th : c.y1;
      if (!mm_box_of_draw(&d, &all)) {
         wrong_bounds++;
         continue;
      }
      if (!mm_box_of_copy(&d, normalized, (uint32_t)tw, (uint32_t)th, c, &out)) {
         refused++;
         continue;
      }
      copies++;
      unsigned in = 0, covered = 0;
      for (int y = 0; y < CT_H; y++)
         for (int x = 0; x < CT_W; x++) {
            const double px = x + 0.5, py = y + 0.5;
            if (px < x0 || px >= x1 || py < y0 || py >= y1)
               continue;
            covered++;
            wrong_bounds += x < all.x0 || x >= all.x1 || y < all.y0 || y >= all.y1;
            const double t = u0 + (px - x0) / (x1 - x0) * (u1 - u0), s = v0 + (py - y0) / (y1 - y0) * (v1 - v0);
            const bool inside = x >= out.x0 && x < out.x1 && y >= out.y0 && y < out.y1;
            in += inside;
            if (ct_meets(t, c.x0, c.x1, tw) && ct_meets(s, c.y0, c.y1, th)) {
               wrong += !inside;
               tight_wrong += x < out.x0 + 6 || x >= out.x1 - 6 || y < out.y0 + 6 || y >= out.y1 - 6;
            }
         }
      small += covered ? (double)in / covered : 0;
   }
   CHECK(!wrong && !wrong_bounds, "content bounds: %u pixels with content outside the copy's rectangle, %u covered pixels "
         "outside the draw's", wrong, wrong_bounds);
   CHECK(copies > 3500, "content bounds: %u of 4000 straight copies were followed (%u refused)", copies, refused);
   CHECK(tight_wrong, "content bounds: a rectangle six pixels too small went unnoticed: the check sees nothing");
   printf("mali-metal: content bounds: %u copies, no pixel lost; %.0f%% of a copy's pixels kept on average\n", copies,
          100.0 * small / (copies ? copies : 1));

   /* what must not be followed: turned, sheared in the texture, in perspective, behind the eye, past the buffer */
   struct ct_vertex q[4];
   memset(q, 0, sizeof(q));
   const float id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, one[4] = {1, 1, 0, 0};
   static const float sq[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f}};
   struct mm_box_draw d = {.vertices = (const uint8_t *)q, .size = sizeof(q), .stride = sizeof(q[0]), .uv = 16, .count = 4,
                           .strip = true, .mvp = id, .tm = one, .viewport = {0, 0, 64, 64}};
   const struct mm_box c = {10, 10, 20, 20};
   struct mm_box out;
   for (unsigned what = 0; what < 6; what++) {
      d.size = sizeof(q);
      for (unsigned i = 0; i < 4; i++) {
         q[i] = (struct ct_vertex){.p = {sq[i][0], sq[i][1], 0, 1}, .uv = {(sq[i][0] + 0.5f) * 32, (0.5f - sq[i][1]) * 32}};
         if (what == 1) { /* a tenth of a turn */
            q[i].p[0] = sq[i][0] * 0.81f - sq[i][1] * 0.59f;
            q[i].p[1] = sq[i][0] * 0.59f + sq[i][1] * 0.81f;
         }
      }
      if (what == 2)
         q[3].uv[0] += 3;
      if (what == 3)
         q[3].p[3] = 1.5f;
      if (what == 4)
         q[2].p[3] = -1;
      if (what == 5)
         d.size -= sizeof(q[0]) / 2 + 16;
      const bool followed = mm_box_of_copy(&d, false, 32, 32, c, &out);
      CHECK(followed == (what == 0), "content bounds: case %u was %s", what, followed ? "followed" : "refused");
   }
}

/* ---- the driver ---- */

struct ct_ctx {
   NmbDevice *dev;
   NmbTexture *main, *layer, *other, *tint;
   NmbBuffer *verts;
   NmbSampler *clamp, *repeat;
   NmbEvent *ev;
   NmbRenderPipeline *rp;
};

static NmbRenderPipeline *
ct_pipeline(NmbDevice *dev, NmbFunction *vs, NmbFunction *fs)
{
   struct NmbRenderPipelineDescriptor *d = calloc(1, sizeof(*d));
   d->vertex = vs;
   d->fragment = fs;
   d->colors[0] = (struct NmbColorAttachment){.format = 80, .write_mask = 0xf, .blending = 1, .source_rgb = 1,
                                              .destination_rgb = 5, .source_alpha = 1, .destination_alpha = 5};
   d->vertex_inputs = 1;
   d->attributes[0] = (struct NmbVertexAttribute){31 /* float4 */, 0, 0};
   d->attributes[1] = (struct NmbVertexAttribute){29 /* float2 */, 16, 0};
   d->layouts[0] = (struct NmbVertexLayout){sizeof(struct ct_vertex), 1, 1};
   NmbRenderPipeline *p = mmd_render_pipeline_new(dev, d);
   free(d);
   return p;
}

enum { CT_NONE = 0, CT_COPY = 1, CT_ICON = 2 };

/* one encoder on TARGET: load (1 load, 2 clear to CLEAR), and nothing, a full copy of FROM, or an icon-sized draw */
static bool
ct_pass(const struct ct_ctx *c, NmbCommandBuffer *cb, NmbTexture *target, unsigned load, double clear, unsigned draw,
        NmbTexture *from, NmbSampler *smp)
{
   struct NmbRenderPassDescriptor rp = {.width = 256, .height = 192};
   rp.colors[0] = (struct NmbPassAttachment){.texture = target, .load = load, .store = 1, .clear = {clear, 0, 0, clear}};
   NmbEncoder *e = mmd_render_encoder_new(cb, &rp);
   bool ok = e != NULL;
   if (ok && draw) {
      static const float white[8] = {1, 1, 1, 1, 0, 0, 0, 0}, id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1},
                         tm[4] = {1, 1, 0, 0};
      ok = mmd_render_set_pipeline(e, c->rp) &&
           mmd_encoder_set_buffer(e, 1, c->verts, draw == CT_ICON ? 4 * sizeof(struct ct_vertex) : 0, 0) &&
           mmd_encoder_set_bytes(e, 1, white, sizeof(white), 1) && mmd_encoder_set_bytes(e, 1, id, sizeof(id), 2) &&
           mmd_encoder_set_bytes(e, 1, tm, sizeof(tm), 3) && mmd_encoder_set_bytes(e, 2, white, sizeof(white), 0) &&
           mmd_encoder_set_texture(e, 2, from, 0) && mmd_encoder_set_sampler(e, 2, smp, 0) &&
           mmd_render_draw(e, 4 /* triangle strip */, 0, 4, 1, 0);
   }
   if (!ok) {
      if (e)
         mmd_encoder_discard(e);
      return false;
   }
   return mmd_encoder_end(e);
}

enum { CT_FRAME, CT_EVENT, CT_BLIT, CT_COLOURED, CT_REPEAT, CT_OTHER, CT_FIRST_LOAD, CT_FRAMES };
static const char *const ct_names[] = {"empty, icon, empty", "an event between", "a blit between", "cleared to a colour",
                                       "a repeating sampler", "another layer between", "a layer loaded, not cleared"};

static bool
ct_frame(const struct ct_ctx *c, unsigned what, int on, unsigned *passes, uint64_t *draws, unsigned *bounded)
{
   mm_content_bounds = on;
   NmbQueue *q = mmd_queue_new(c->dev);
   NmbCommandBuffer *cb = q ? mmd_command_buffer_new(q) : NULL;
   struct mm_fake_gpu *f = mm_objects_fake_gpu(c->dev);
   const unsigned subs = f ? f->nr_submits : 0;
   struct mm_draw_stats s0, s1;
   mm_objects_draw_stats(c->dev, &s0);
   NmbSampler *smp = what == CT_REPEAT ? c->repeat : c->clamp;
   const double clear = what == CT_COLOURED ? 0.5 : 0;
   bool ok = cb && f;
   for (unsigned icon = 0; ok && icon < 3; icon++) {
      ok = ct_pass(c, cb, c->layer, what == CT_FIRST_LOAD ? 1 : 2, clear, icon == 1 ? CT_ICON : CT_NONE, c->tint, c->clamp);
      if (ok && what == CT_EVENT)
         ok = mmd_command_buffer_signal_event(cb, c->ev, 1);
      if (ok && what == CT_BLIT) {
         NmbEncoder *b = mmd_blit_encoder_new(cb);
         ok = b && mmd_encoder_end(b);
      }
      if (ok && what == CT_OTHER)
         ok = ct_pass(c, cb, c->other, 2, 0, CT_ICON, c->tint, c->clamp);
      ok = ok && ct_pass(c, cb, c->main, 1, 0, CT_COPY, c->layer, smp);
   }
   ok = ok && mmd_command_buffer_commit(cb) && mmd_command_buffer_wait(cb, 5000) == 0;
   CHECK(ok, "content bounds (%s, %d): the frame ran: %s", ct_names[what], on, mmd_last_error());
   mm_objects_draw_stats(c->dev, &s1);
   *draws = s1.draws - s0.draws;
   *passes = ok ? f->nr_submits - subs : 0;
   *bounded = 0;
   for (unsigned i = subs; ok && i < f->nr_submits; i++) {
      const struct mm_fake_submit *sub = &f->submits[i % MM_FAKE_MAX_SUBMITS];
      char *text = NULL;
      const bool v = !sub->vtc_jc || mm_test_decode(f, sub->vtc_jc, &text);
      free(text);
      text = NULL;
      const bool g = !sub->frag_jc || mm_test_decode(f, sub->frag_jc, &text);
      CHECK(v && g, "content bounds (%s, %d): submit %u decodes clean:\n%s", ct_names[what], on, i - subs, text ? text : "");
      ok = ok && v && g;
      unsigned mx = 0;
      bool small = false;
      for (const char *at = text; at && (at = strstr(at, "Bound Max X:")); at++)
         small |= sscanf(at, "Bound Max X: %u", &mx) == 1 && mx < 256 / 16 - 1;
      *bounded += small;
      if (getenv("MM_TEST_TELL") && text)
         printf("%s\n", text);
      free(text);
   }
   if (cb)
      mmd_command_buffer_release(cb);
   if (q)
      mmd_queue_release(q);
   mm_content_bounds = -1;
   return ok;
}

void
mm_test_content(void)
{
   ct_math();
   NmbDevice *dev = mmd_device_open("fake", NULL);
   CHECK(dev, "content bounds device: %s", mmd_last_error());
   if (!dev)
      return;
   struct ct_ctx c = {.dev = dev};
   mm_content_test = 1;
   NmbLibrary *vl = mmd_library_new(dev, mm_tint_vs_bc, mm_tint_vs_bc_size, true);
   NmbLibrary *fl = mmd_library_new(dev, mm_tint_fs_bc, mm_tint_fs_bc_size, true);
   NmbFunction *vs = vl ? mmd_function_new(vl, "mm_tint_vs") : NULL;
   NmbFunction *fs = fl ? mmd_function_new(fl, "mm_tint_fs") : NULL;
   struct ct_vertex v[8];
   memset(v, 0, sizeof(v));
   for (unsigned i = 0; i < 4; i++) {
      const float x = (float)(i & 1), y = (float)(i >> 1);
      v[i] = (struct ct_vertex){.p = {2 * x - 1, 1 - 2 * y, 0, 1}, .uv = {x, y}};
      v[4 + i] = (struct ct_vertex){.p = {-0.5f + 0.25f * x, 0.5f - 0.25f * y, 0, 1}, .uv = {x, y}};
   }
   c.verts = mmd_buffer_new(dev, sizeof(v), 0, v);
   struct NmbTextureDescriptor td = {.type = 2, .format = 80, .width = 256, .height = 192, .levels = 1, .samples = 1,
                                     .usage = 5, .options = 2 << 4};
   c.main = mmd_texture_new(dev, &td);
   c.layer = mmd_texture_new(dev, &td);
   c.other = mmd_texture_new(dev, &td);
   td.width = td.height = 32;
   c.tint = mmd_texture_new(dev, &td);
   struct NmbSamplerDescriptor sd = {.min_filter = 1, .mag_filter = 1, .normalized = 1, .lod_max = 1000};
   c.clamp = mmd_sampler_new(dev, &sd);
   sd.s_address = sd.t_address = 2;
   c.repeat = mmd_sampler_new(dev, &sd);
   c.ev = mmd_event_new(dev, false);
   c.rp = vs && fs ? ct_pipeline(dev, vs, fs) : NULL;
   const bool made = c.verts && c.main && c.layer && c.other && c.tint && c.clamp && c.repeat && c.ev && c.rp;
   CHECK(made, "content bounds: the frame's objects: %s", mmd_last_error());
   /* on: the passes and draws left. The frame: the first clear runs (nothing was known), its copy is left out with its
    * pass; the icon's clear and copy run, small; the last clear runs over the icon only, and its copy is left out */
   static const struct {
      unsigned passes, draws, bounded;
   } want[CT_FRAMES] = {
      [CT_FRAME] = {4, 2, 3},      [CT_EVENT] = {6, 4, 0}, [CT_BLIT] = {6, 4, 0},       [CT_COLOURED] = {6, 4, 0},
      [CT_REPEAT] = {6, 4, 2},     [CT_OTHER] = {7, 5, 5}, [CT_FIRST_LOAD] = {6, 4, 1},
   };
   for (unsigned what = 0; made && what < CT_FRAMES; what++) {
      for (int on = 0; on <= 1; on++) {
         unsigned passes = 0, bounded = 0;
         uint64_t draws = 0;
         const bool ok = ct_frame(&c, what, on, &passes, &draws, &bounded);
         const unsigned wp = on ? want[what].passes : what == CT_OTHER ? 9 : 6;
         const unsigned wd = on ? want[what].draws : what == CT_OTHER ? 7 : 4, wb = on ? want[what].bounded : 0;
         CHECK(ok && passes == wp && draws == wd && bounded == wb, "content bounds (%s, %s): %u passes (want %u), %llu "
               "draws (want %u), %u of them small (want %u)", ct_names[what], on ? "on" : "off", passes, wp,
               (unsigned long long)draws, wd, bounded, wb);
      }
   }
   /* the corners moved between the draw and the commit: noticed, and all of it off from then on */
   if (made) {
      mm_content_bounds = 1;
      NmbQueue *q = mmd_queue_new(dev);
      NmbCommandBuffer *cb = q ? mmd_command_buffer_new(q) : NULL;
      bool ok = cb && ct_pass(&c, cb, c.main, 1, 0, CT_ICON, c.tint, c.clamp);
      ((struct ct_vertex *)mmd_buffer_contents(c.verts))[7].p[0] = 0.9f;
      ok = ok && mmd_command_buffer_commit(cb) && mmd_command_buffer_wait(cb, 5000) == 0;
      CHECK(ok && mm_content_bounds == 0, "content bounds: corners moved after the draw went unnoticed (%d): %s",
            mm_content_bounds, mmd_last_error());
      mm_content_bounds = -1;
      if (cb)
         mmd_command_buffer_release(cb);
      if (q)
         mmd_queue_release(q);
   }
   mm_content_test = 0;
   if (c.ev)
      mmd_event_release(c.ev);
   mmd_render_pipeline_release(c.rp);
   mmd_sampler_release(c.clamp);
   mmd_sampler_release(c.repeat);
   mmd_texture_release(c.tint);
   mmd_texture_release(c.other);
   mmd_texture_release(c.layer);
   mmd_texture_release(c.main);
   mmd_buffer_release(c.verts);
   mmd_function_release(vs);
   mmd_function_release(fs);
   mmd_library_release(vl);
   mmd_library_release(fl);
   mmd_device_release(dev);
}
