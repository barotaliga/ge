// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE ORIGINAL'S SIDE OF THE PATCH GRID CHECK (a working-area tool, porting/README.md): built
// around Quake III Arena's own patch code (`renderer/tr_curve.c`, included whole), it reads a
// map file, cuts every curved patch into the grid the game draws (`R_SubdividePatchToGrid`, the
// vertex colours as stored) and prints each grid in the lines `brush grid --out` prints
// (genres/brush/tool.cpp), so the two are held to each other by text: a float is its 32 bits.
//
//   original <map.bsp> [<subdivisions>] [alone]  > theirs.txt
//
// <subdivisions> stands for the game's r_subdivisions (4 by default). The game's later passes
// over its grids (`R_StitchAllPatches`: a line added where two patches of a group meet on unlike
// edges; `R_FixSharedVertexLodError`: lines that share an edge point given one level of detail)
// are run on the grids too, as its map loader runs them, unless `alone` is given. Those passes
// live in the loader's file among much else, so run.sh cuts them out of the checkout into
// `seams.inc` (from `R_MergedWidthPoints` up to `R_MovePatchSurfacesToHunk`) and this file takes
// them in; nothing of them is kept here. The levels are printed as they stand after the passes
// (the game's last step, moving its grids, then loses every row's level: ours does not thin
// rows for that reason).
//
// One of the stitching's walks reads a level one past the end of its table. The game's
// allocator makes that a tiny number or stale memory; here every block is zeroed with room
// after it, so it reads 0 (the line always stays), which is what ours takes it for.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The patch code needs none of the GL calls: only these names.
#define __QGL_H__
typedef unsigned int GLuint;
typedef unsigned int GLenum;

#include "tr_curve.c"

refimport_t ri;
static cvar_t g_subdivisions;
cvar_t *r_subdivisions = &g_subdivisions;
void Com_Memset(void *dest, const int val, const size_t count) { memset(dest, val, count); }
void Com_Memcpy(void *dest, const void *src, const size_t count) { memcpy(dest, src, count); }
void QDECL Com_Printf(const char *fmt, ...) {}
void QDECL Com_Error(int level, const char *fmt, ...) { exit(3); }
static void *grab(int bytes) { return calloc(1, (size_t)bytes + 16); }
static void drop(void *p) { free(p); }
static void QDECL say(int level, const char *fmt, ...) {}

static world_t s_worldData;
#include "seams.inc"

static unsigned bits(float f) {
  unsigned u;
  memcpy(&u, &f, 4);
  return u;
}

int main(int argc, char **argv) {
  FILE *f;
  long size;
  byte *file;
  dheader_t *head;
  dsurface_t *faces;
  drawVert_t *verts;
  int count, n, i, k;
  int *faceOf;
  static drawVert_t points[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
  if (argc < 2) {
    fprintf(stderr, "original: usage: original <map.bsp> [<subdivisions>] [alone]\n");
    return 2;
  }
  g_subdivisions.value = argc > 2 ? (float)atof(argv[2]) : 4;
  ri.Malloc = grab;
  ri.Free = drop;
  ri.Printf = say;
  f = fopen(argv[1], "rb");
  if (!f) {
    fprintf(stderr, "original: cannot open %s\n", argv[1]);
    return 2;
  }
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  file = malloc(size);
  if (fread(file, 1, size, f) != (size_t)size) return 2;
  fclose(f);
  head = (dheader_t *)file;
  faces = (dsurface_t *)(file + head->lumps[LUMP_SURFACES].fileofs);
  count = head->lumps[LUMP_SURFACES].filelen / (int)sizeof(dsurface_t);
  verts = (drawVert_t *)(file + head->lumps[LUMP_DRAWVERTS].fileofs);
  s_worldData.surfaces = calloc((size_t)count + 1, sizeof(msurface_t));
  faceOf = calloc((size_t)count + 1, sizeof(int));
  for (n = 0; n < count; ++n) {
    srfGridMesh_t *grid;
    vec3_t low, high, reach;
    if (faces[n].surfaceType != MST_PATCH) continue;
    memcpy(points, verts + faces[n].firstVert,
           sizeof(drawVert_t) * faces[n].patchWidth * faces[n].patchHeight);
    grid = R_SubdividePatchToGrid(faces[n].patchWidth, faces[n].patchHeight, points);
    /* The group's ball, as the loader takes it from the face. */
    for (k = 0; k < 3; ++k) {
      low[k] = faces[n].lightmapVecs[0][k];
      high[k] = faces[n].lightmapVecs[1][k];
    }
    VectorAdd(low, high, high);
    VectorScale(high, 0.5f, grid->lodOrigin);
    VectorSubtract(low, grid->lodOrigin, reach);
    grid->lodRadius = VectorLength(reach);
    faceOf[s_worldData.numsurfaces] = n;
    s_worldData.surfaces[s_worldData.numsurfaces++].data = (surfaceType_t *)grid;
  }
  if (argc < 4) {
    R_StitchAllPatches();
    R_FixSharedVertexLodError();
  }
  for (n = 0; n < s_worldData.numsurfaces; ++n) {
    const srfGridMesh_t *grid = (const srfGridMesh_t *)s_worldData.surfaces[n].data;
    printf("patch %d %d %d\nc", faceOf[n], grid->width, grid->height);
    for (i = 0; i < grid->width; ++i) printf(" %08x", bits(grid->widthLodError[i]));
    printf("\nr");
    for (i = 0; i < grid->height; ++i) printf(" %08x", bits(grid->heightLodError[i]));
    printf("\n");
    for (i = 0; i < grid->width * grid->height; ++i) {
      const drawVert_t *v = &grid->verts[i];
      printf("v");
      for (k = 0; k < 3; ++k) printf(" %08x", bits(v->xyz[k]));
      for (k = 0; k < 2; ++k) printf(" %08x", bits(v->st[k]));
      for (k = 0; k < 2; ++k) printf(" %08x", bits(v->lightmap[k]));
      for (k = 0; k < 3; ++k) printf(" %08x", bits(v->normal[k]));
      printf(" %02x%02x%02x%02x\n", v->color[0], v->color[1], v->color[2], v->color[3]);
    }
  }
  return 0;
}
