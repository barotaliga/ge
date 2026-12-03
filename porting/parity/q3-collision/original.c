// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE ORIGINAL'S SIDE OF THE 46 COLLISION PARITY CHECK (a working-area tool, porting/README.md):
// built against Quake III Arena's own collision files (run.sh names them), it loads one map,
// makes a deterministic set of box sweeps, position tests and point contents queries through the
// world and its brush models, and prints each query with the original's answer as float bits.
// `ours.cpp` reads that file and holds genres/brush's tracer to it bit for bit.
//
//   original <map.bsp> <cases> [--patches]  > cases.txt
//   original <map.bsp> <cases> --near <x> <y> <z> <reach>  > cases.txt
//
// `--near` asks about one place: lines through the ball of `reach` round it, each swept three
// times, as a point, as a box of half 2 and as a box of half 8, by what stops a shot.
//
// A line is `T` (a sweep: start, end, mins, maxs, mask, model | all solid, start solid, fraction,
// end, plane normal and distance, surface flags, contents), `C` (contents: point, model | bits) or,
// with --patches, `P`/`p`/`f` (a patch's counts, a plane, a facet). Every number is eight hex
// digits: a float's bits or an integer.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../game/q_shared.h"
#include "cm_local.h"
#include "cm_patch.h"

// ---- what the collision files ask of the rest of the program -----------------------------------
static const char *g_path;
void QDECL Com_Error(int level, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr, "original: error %d: ", level);
  vfprintf(stderr, fmt, ap);
  fprintf(stderr, "\n");
  va_end(ap);
  exit(2);
}
void QDECL Com_Printf(const char *fmt, ...) { (void)fmt; }
void QDECL Com_DPrintf(const char *fmt, ...) { (void)fmt; }
void Com_Memset(void *dest, const int val, const size_t count) { memset(dest, val, count); }
void Com_Memcpy(void *dest, const void *src, const size_t count) { memcpy(dest, src, count); }
#undef Hunk_Alloc
#undef Z_Malloc
void *Hunk_Alloc(int size, ha_pref preference) { (void)preference; return calloc(1, size ? size : 1); }
void *Hunk_AllocDebug(int size, ha_pref preference, char *label, char *file, int line) {
  (void)preference; (void)label; (void)file; (void)line;
  return calloc(1, size ? size : 1);
}
void *Z_Malloc(int size) { return calloc(1, size ? size : 1); }
void *Z_MallocDebug(int size, char *label, char *file, int line) {
  (void)label; (void)file; (void)line;
  return calloc(1, size ? size : 1);
}
void Z_Free(void *ptr) { free(ptr); }
int FS_ReadFile(const char *qpath, void **buffer) {
  FILE *f = fopen(g_path, "rb");
  long n;
  (void)qpath;
  if (!f) { if (buffer) *buffer = NULL; return -1; }
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (buffer) {
    *buffer = malloc(n + 1);
    if (fread(*buffer, 1, n, f) != (size_t)n) exit(2);
  }
  fclose(f);
  return (int)n;
}
void FS_FreeFile(void *buffer) { free(buffer); }
unsigned Com_BlockChecksum(const void *buffer, int length) { (void)buffer; return (unsigned)length; }
static cvar_t g_zero = {0};
cvar_t *Cvar_Get(const char *var_name, const char *value, int flags) {
  cvar_t *c = calloc(1, sizeof(cvar_t));
  (void)var_name; (void)flags;
  c->string = (char *)value;
  c->value = (float)atof(value);
  c->integer = atoi(value);
  (void)g_zero;
  return c;
}
void BotDrawDebugPolygons(void (*drawPoly)(int color, int numPoints, float *points), int value) {
  (void)drawPoly; (void)value;
}

// ---- the cases --------------------------------------------------------------------------------
static unsigned g_rng = 0x9e3779b9u;
static unsigned rnd(void) {
  g_rng ^= g_rng << 13;
  g_rng ^= g_rng >> 17;
  g_rng ^= g_rng << 5;
  return g_rng;
}
static float unit(void) { return (float)(rnd() >> 8) / 16777216.0f; }  // 0..1
static float span(float lo, float hi) { return lo + (hi - lo) * unit(); }
static unsigned bits(float f) {
  unsigned u;
  memcpy(&u, &f, 4);
  return u;
}

static const float kBoxes[][6] = {
    {0, 0, 0, 0, 0, 0},
    {-15, -15, -24, 15, 15, 32},
    {-15, -15, -24, 15, 15, 16},
    {-8, -8, -8, 8, 8, 8},
    {-1, -1, -1, 1, 1, 1},
    {-32, -32, 0, 32, 32, 64},
    {-3, -10, -2, 20, 5, 40},
};
#define BOXES ((int)(sizeof(kBoxes) / sizeof(kBoxes[0])))
static const int kMasks[] = {
    1 | 0x10000 | 0x2000000,   // what stops a player
    1 | 0x2000000 | 0x4000000, // what stops a shot
    -1,
    1,
    8 | 16 | 32,               // liquids
    1 | 0x10000,
};
#define MASKS ((int)(sizeof(kMasks) / sizeof(kMasks[0])))

static void contents_case(const vec3_t p, int model) {
  int c = CM_PointContents(p, CM_InlineModel(model));
  printf("C %08x %08x %08x %08x | %08x\n", bits(p[0]), bits(p[1]), bits(p[2]), (unsigned)model, (unsigned)c);
}

// How many sweeps a curved patch changed the answer of (told on the error stream at the end).
static int g_by_patch, g_sweeps;
extern cvar_t *cm_noCurves;

static void sweep(const vec3_t start, const vec3_t end, const float *box, int mask, int model, trace_t *tr) {
  vec3_t mins, maxs;
  trace_t flat;
  VectorSet(mins, box[0], box[1], box[2]);
  VectorSet(maxs, box[3], box[4], box[5]);
  cm_noCurves->integer = 1;
  CM_BoxTrace(&flat, start, end, mins, maxs, CM_InlineModel(model), mask, qfalse);
  cm_noCurves->integer = 0;
  CM_BoxTrace(tr, start, end, mins, maxs, CM_InlineModel(model), mask, qfalse);
  ++g_sweeps;
  if (flat.fraction != tr->fraction || flat.allsolid != tr->allsolid || flat.startsolid != tr->startsolid) ++g_by_patch;
  printf("T %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x |"
         " %x %x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
         bits(start[0]), bits(start[1]), bits(start[2]), bits(end[0]), bits(end[1]), bits(end[2]),
         bits(mins[0]), bits(mins[1]), bits(mins[2]), bits(maxs[0]), bits(maxs[1]), bits(maxs[2]),
         (unsigned)mask, (unsigned)model, tr->allsolid ? 1 : 0, tr->startsolid ? 1 : 0,
         bits(tr->fraction), bits(tr->endpos[0]), bits(tr->endpos[1]), bits(tr->endpos[2]),
         bits(tr->plane.normal[0]), bits(tr->plane.normal[1]), bits(tr->plane.normal[2]),
         bits(tr->plane.dist), (unsigned)tr->surfaceFlags, (unsigned)tr->contents);
}

// A move a body might make from `at`: long, short, tiny, straight down, along one axis, or none.
static void delta(vec3_t d) {
  float len;
  int k;
  switch (rnd() % 8) {
    case 0: VectorSet(d, 0, 0, 0); return;
    case 1: VectorSet(d, 0, 0, -span(0.0f, 300.0f)); return;
    case 2: VectorSet(d, 0, 0, -0.25f); return;
    case 3:
      VectorSet(d, 0, 0, 0);
      d[rnd() % 3] = span(-200.0f, 200.0f);
      return;
    case 4: len = 0.5f; break;
    case 5: len = 8.0f; break;
    default: len = 600.0f; break;
  }
  for (k = 0; k < 3; ++k) d[k] = span(-len, len);
  if (rnd() % 3 == 0) d[2] = 0;
}

static int origins(vec3_t *out, int max) {
  const char *s = CM_EntityString();
  int n = 0;
  while (n < max && (s = strstr(s, "\"origin\"")) != NULL) {
    float x, y, z;
    s += 8;
    if (sscanf(s, " \"%f %f %f\"", &x, &y, &z) == 3) {
      VectorSet(out[n], x, y, z);
      ++n;
    }
  }
  return n;
}

static void dump_patches(void) {
  int i, j, k;
  for (i = 0; i < cm.numSurfaces; ++i) {
    const cPatch_t *s = cm.surfaces[i];
    const struct patchCollide_s *pc;
    if (!s) continue;
    pc = s->pc;
    printf("P %08x %08x %08x %08x %08x %08x %08x %08x %08x\n", (unsigned)i, (unsigned)pc->numPlanes,
           (unsigned)pc->numFacets, bits(pc->bounds[0][0]), bits(pc->bounds[0][1]), bits(pc->bounds[0][2]),
           bits(pc->bounds[1][0]), bits(pc->bounds[1][1]), bits(pc->bounds[1][2]));
    for (j = 0; j < pc->numPlanes; ++j)
      printf("p %08x %08x %08x %08x %08x\n", bits(pc->planes[j].plane[0]), bits(pc->planes[j].plane[1]),
             bits(pc->planes[j].plane[2]), bits(pc->planes[j].plane[3]), (unsigned)pc->planes[j].signbits);
    for (j = 0; j < pc->numFacets; ++j) {
      const facet_t *f = &pc->facets[j];
      printf("f %08x %08x", (unsigned)f->surfacePlane, (unsigned)f->numBorders);
      for (k = 0; k < f->numBorders; ++k) printf(" %08x %x", (unsigned)f->borderPlanes[k], f->borderInward[k] ? 1 : 0);
      printf("\n");
    }
  }
}

int main(int argc, char **argv) {
  static vec3_t spots[4096];
  vec3_t lo, hi, at, d, end;
  trace_t tr;
  int checksum, cases, n, i, made = 0, models, patches;
  if (argc < 3) {
    fprintf(stderr, "original: usage: original <map.bsp> <cases> [--patches]\n");
    return 2;
  }
  g_path = argv[1];
  cases = atoi(argv[2]);
  CM_LoadMap("maps/parity.bsp", qfalse, &checksum);
  if (argc > 3 && !strcmp(argv[3], "--patches")) {
    dump_patches();
    return 0;
  }
  if (argc > 7 && !strcmp(argv[3], "--near")) {
    static const float kProbes[3][6] = {{0, 0, 0, 0, 0, 0}, {-2, -2, -2, 2, 2, 2}, {-8, -8, -8, 8, 8, 8}};
    const float reach = (float)atof(argv[7]);
    for (; made < cases; ++made) {
      for (i = 0; i < 3; ++i) {
        const float mid = (float)atof(argv[4 + i]);
        at[i] = span(mid - reach, mid + reach);
        end[i] = span(mid - reach, mid + reach);
      }
      for (i = 0; i < 3; ++i) sweep(at, end, kProbes[i], kMasks[1], 0, &tr);
    }
    return 0;
  }
  models = CM_NumInlineModels();
  CM_ModelBounds(CM_InlineModel(0), lo, hi);
  n = origins(spots, 4096);

  // Chains from the places things stand: each move starts where the last one ended.
  while (made < cases * 2 / 5 && n > 0) {
    const float *box = kBoxes[rnd() % BOXES];
    int mask = kMasks[rnd() % MASKS], step;
    VectorCopy(spots[rnd() % n], at);
    at[2] += span(0.0f, 2.0f);
    for (step = 0; step < 24 && made < cases * 2 / 5; ++step, ++made) {
      delta(d);
      VectorAdd(at, d, end);
      sweep(at, end, box, mask, 0, &tr);
      if (rnd() % 4 == 0) contents_case(tr.endpos, 0);
      if (!tr.allsolid) VectorCopy(tr.endpos, at);
    }
  }
  // Anywhere in the world's bounds.
  for (; made < cases * 3 / 5; ++made) {
    for (i = 0; i < 3; ++i) at[i] = span(lo[i] - 16.0f, hi[i] + 16.0f);
    delta(d);
    VectorAdd(at, d, end);
    sweep(at, end, kBoxes[rnd() % BOXES], kMasks[rnd() % MASKS], 0, &tr);
    contents_case(at, 0);
  }
  // Round the curved patches: across one's bounds, short moves beside it, and standing in it.
  for (i = 0, patches = 0; i < cm.numSurfaces; ++i) patches += cm.surfaces[i] ? 1 : 0;
  for (; made < cases * 17 / 20 && patches > 0; ++made) {
    const struct patchCollide_s *pc;
    int pick = (int)(rnd() % (unsigned)cm.numSurfaces);
    float grow = rnd() % 2 ? 40.0f : 4.0f;
    while (!cm.surfaces[pick]) pick = (pick + 1) % cm.numSurfaces;
    pc = cm.surfaces[pick]->pc;
    for (i = 0; i < 3; ++i) {
      at[i] = span(pc->bounds[0][i] - grow, pc->bounds[1][i] + grow);
      end[i] = span(pc->bounds[0][i] - grow, pc->bounds[1][i] + grow);
    }
    switch (rnd() % 4) {
      case 0: VectorCopy(at, end); break;
      case 1: delta(d); VectorAdd(at, d, end); break;
      default: break;
    }
    sweep(at, end, kBoxes[rnd() % BOXES], kMasks[rnd() % MASKS], 0, &tr);
    // And on from where it stopped, as a body sliding along the patch would.
    if (!tr.allsolid && tr.fraction < 1.0f && made + 1 < cases * 17 / 20) {
      VectorCopy(tr.endpos, at);
      delta(d);
      VectorAdd(at, d, end);
      sweep(at, end, kBoxes[rnd() % BOXES], kMasks[rnd() % MASKS], 0, &tr);
      ++made;
    }
  }
  // Through each brush model, in its own frame.
  for (; made < cases && models > 1; ++made) {
    int model = 1 + (int)(rnd() % (unsigned)(models - 1));
    vec3_t mlo, mhi;
    CM_ModelBounds(CM_InlineModel(model), mlo, mhi);
    for (i = 0; i < 3; ++i) {
      at[i] = span(mlo[i] - 48.0f, mhi[i] + 48.0f);
      end[i] = rnd() % 5 == 0 ? at[i] : span(mlo[i] - 48.0f, mhi[i] + 48.0f);
    }
    if (rnd() % 6 == 0) VectorCopy(at, end);
    sweep(at, end, kBoxes[rnd() % BOXES], kMasks[rnd() % MASKS], model, &tr);
    contents_case(at, model);
    contents_case(tr.endpos, model);
  }
  fprintf(stderr, "original: %d sweeps, %d of them answered by a curved patch\n", g_sweeps, g_by_patch);
  return 0;
}
