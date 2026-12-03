// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE ORIGINAL'S SIDE OF THE PATCH GRID CHECK (a working-area tool, porting/README.md): built
// around Quake III Arena's own patch code (`renderer/tr_curve.c`, included whole), it reads a
// map file, cuts every curved patch into the grid the game draws (`R_SubdividePatchToGrid`, the
// vertex colours as stored) and prints each grid in the lines `brush grid --out` prints
// (genres/brush/tool.cpp), so the two are held to each other by text: a float is its 32 bits.
//
//   original <map.bsp> [<subdivisions>]  > theirs.txt
//
// <subdivisions> stands for the game's r_subdivisions (4 by default). The game's later passes
// over its grids (rows added where two patches meet on unlike edges) are not run: this is one
// patch at a time.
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
static void *grab(int bytes) { return malloc(bytes ? bytes : 1); }
static void drop(void *p) { free(p); }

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
  static drawVert_t points[MAX_PATCH_SIZE * MAX_PATCH_SIZE];
  if (argc < 2) {
    fprintf(stderr, "original: usage: original <map.bsp> [<subdivisions>]\n");
    return 2;
  }
  g_subdivisions.value = argc > 2 ? (float)atof(argv[2]) : 4;
  ri.Malloc = grab;
  ri.Free = drop;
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
  for (n = 0; n < count; ++n) {
    srfGridMesh_t *grid;
    if (faces[n].surfaceType != MST_PATCH) continue;
    memcpy(points, verts + faces[n].firstVert,
           sizeof(drawVert_t) * faces[n].patchWidth * faces[n].patchHeight);
    grid = R_SubdividePatchToGrid(faces[n].patchWidth, faces[n].patchHeight, points);
    printf("patch %d %d %d\nc", n, grid->width, grid->height);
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
    R_FreeSurfaceGridMesh(grid);
  }
  return 0;
}
