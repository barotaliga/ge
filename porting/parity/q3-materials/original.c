// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE ORIGINAL'S SIDE OF THE MATERIAL PARITY CHECK (a working-area tool, porting/README.md): built
// around Quake III Arena's own shader script reader (`renderer/tr_shader.c`, included whole so
// its file-local state can be read), it loads the scripts given, looks each name up as a map
// surface with a lightmap would (`R_FindShader`), and prints what the reader made of it in the
// lines `brush material --out` prints (genres/brush/material_text.cpp), so the two are held to
// each other by text.
//
//   original --names=<file> [--pictures=<file>] [--videos=<file>] [--no-join] [--no-add]
//            <script.shader>...  > theirs.txt
//
// The scripts are in the game's listing order. --names is the materials to look up, one a line.
// --pictures and --videos list the files that exist, one a line (without --pictures every picture
// is there; without --videos no video plays); a `.tga` picture is also there as its `.jpg`.
// --no-join stands for a card with one texture unit, --no-add for one without the add combine.
//
// Everything the reader asks of the renderer (pictures, videos, memory, the console) is stood in
// for here; a picture is a record of what was asked for, never loaded.
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The reader needs none of the GL calls: only these names.
#define __QGL_H__
typedef unsigned int GLuint;
typedef unsigned int GLenum;
#define GL_MODULATE 0x2100
#define GL_ADD 0x0104
#define GL_DECAL 0x2101
#define GL_REPEAT 0x2901
#define GL_CLAMP 0x2900
extern void (*qglActiveTextureARB)(GLenum texture);

#include "tr_shader.c"

// ---- the renderer's globals the reader touches -------------------------------------------------
refimport_t ri;
trGlobals_t tr;
glconfig_t glConfig;
backEndData_t *backEndData[SMP_FRAMES];
static cvar_t g_off, g_on;
cvar_t *r_printShaders = &g_off, *r_detailTextures = &g_on, *r_vertexLight = &g_off;
cvar_t *r_uiFullScreen = &g_off, *r_smp = &g_off;
void (*qglActiveTextureARB)(GLenum texture);
static void active_texture(GLenum texture) {}

cvar_t *r_ignoreFastPath = &g_off;
void Com_Memset(void *dest, const int val, const size_t count) { memset(dest, val, count); }
void Com_Memcpy(void *dest, const void *src, const size_t count) { memcpy(dest, src, count); }
void R_SyncRenderThread(void) {}
void R_InitSkyTexCoords(float cloudLayerHeight) {}
void RB_StageIteratorGeneric(void) {}
void RB_StageIteratorSky(void) {}
void RB_StageIteratorVertexLitTexture(void) {}
void RB_StageIteratorLightmappedMultitexture(void) {}
void R_DecomposeSort(unsigned sort, int *entityNum, shader_t **shader, int *fogNum, int *dlightMap) {}

void QDECL Com_Printf(const char *fmt, ...) {}
static jmp_buf g_dropped;
void QDECL Com_Error(int level, const char *fmt, ...) { longjmp(g_dropped, 1); }
static void QDECL ref_printf(int level, const char *fmt, ...) {}
static void QDECL ref_error(int level, const char *fmt, ...) { longjmp(g_dropped, 1); }
static void *hunk_alloc(int size, ha_pref pref) { return calloc(1, size ? size : 1); }

// ---- names that exist ----------------------------------------------------------------------------
typedef struct {
  char **names;
  int count;
  int given;
} list_t;
static list_t g_pictures, g_videos;

static void fold(char *s) {
  for (; *s; ++s)
    if (*s >= 'A' && *s <= 'Z') *s += 'a' - 'A';
}
static void read_list(const char *path, list_t *list) {
  char line[4096];
  FILE *f = fopen(path, "r");
  if (!f) {
    fprintf(stderr, "original: cannot open %s\n", path);
    exit(2);
  }
  list->given = 1;
  while (fgets(line, sizeof line, f)) {
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = 0;
    if (!n) continue;
    list->names = realloc(list->names, (list->count + 1) * sizeof(char *));
    list->names[list->count] = strdup(line);
    fold(list->names[list->count++]);
  }
  fclose(f);
}
static int listed(const list_t *list, const char *name) {
  char key[4096];
  int i;
  strncpy(key, name, sizeof key - 1);
  key[sizeof key - 1] = 0;
  fold(key);
  for (i = 0; i < list->count; ++i)
    if (!strcmp(list->names[i], key)) return 1;
  return 0;
}
// The loader's rule: the name by its ending, a .tga that is not there as its .jpg.
static int picture_exists(const char *name) {
  size_t len = strlen(name);
  const char *end;
  char other[4096];
  if (len < 5 || len >= sizeof other) return 0;
  end = name + len - 4;
  if (Q_stricmp(end, ".tga") && Q_stricmp(end, ".jpg") && Q_stricmp(end, ".pcx") && Q_stricmp(end, ".bmp"))
    return 0;
  if (!g_pictures.given || listed(&g_pictures, name)) return 1;
  if (Q_stricmp(end, ".tga")) return 0;
  strcpy(other, name);
  strcpy(other + len - 3, "jpg");
  return listed(&g_pictures, other);
}

// ---- pictures and videos as records of what was asked ------------------------------------------
static char g_last[6][MAX_QPATH];
static int g_last_clamp[6];
static char g_sky[2][MAX_QPATH];  // the far and the near base names of the sky last read

static void note_sky_side(const char *name, int clamp) {
  static const char *suf[6] = {"_rt.tga", "_bk.tga", "_lf.tga", "_ft.tga", "_up.tga", "_dn.tga"};
  size_t base;
  int i;
  memmove(g_last[0], g_last[1], sizeof g_last[0] * 5);
  memmove(g_last_clamp, g_last_clamp + 1, sizeof g_last_clamp[0] * 5);
  Q_strncpyz(g_last[5], name, MAX_QPATH);
  g_last_clamp[5] = clamp;
  base = strlen(g_last[0]);
  if (base < 7) return;
  base -= 7;
  for (i = 0; i < 6; ++i) {
    if (strlen(g_last[i]) != base + 7 || strncmp(g_last[i], g_last[0], base)) return;
    if (strcmp(g_last[i] + base, suf[i]) || g_last_clamp[i] != clamp) return;
  }
  Q_strncpyz(g_sky[clamp ? 0 : 1], g_last[0], base + 1);
}

image_t *R_FindImageFile(const char *name, qboolean mipmap, qboolean allowPicmip, int glWrapClampMode) {
  image_t *image;
  note_sky_side(name, glWrapClampMode == GL_CLAMP);
  if (!picture_exists(name)) return NULL;
  image = calloc(1, sizeof *image);
  Q_strncpyz(image->imgName, name, sizeof image->imgName);
  image->mipmap = mipmap;
  image->allowPicmip = allowPicmip;
  image->wrapClampMode = glWrapClampMode;
  return image;
}

static int g_next_video;
static int play_video(const char *name, int x, int y, int w, int h, int bits) {
  int handle;
  if (!listed(&g_videos, name)) return -1;
  handle = g_next_video++ % 32;
  tr.scratchImage[handle] = calloc(1, sizeof(image_t));
  Q_strncpyz(tr.scratchImage[handle]->imgName, name, MAX_QPATH);
  return handle;
}

// ---- the scripts as the file system lists them -------------------------------------------------
static char **g_scripts;
static char **g_script_names;
static int g_script_count;

static char **list_files(const char *directory, const char *extension, int *numfiles) {
  *numfiles = g_script_count;
  return g_script_names;
}
static void free_file_list(char **list) {}
static int read_file(const char *qpath, void **buffer) {
  int i;
  long size;
  FILE *f = NULL;
  char *data;
  for (i = 0; i < g_script_count; ++i)
    if (!strcmp(qpath + 8, g_script_names[i])) f = fopen(g_scripts[i], "rb");
  if (!f) {
    *buffer = NULL;
    return -1;
  }
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  data = calloc(1, size + 1);
  if (fread(data, 1, size, f) != (size_t)size) exit(2);
  fclose(f);
  *buffer = data;
  return (int)size;
}
static void free_file(void *buffer) {}

// ---- what the reader made, as text -------------------------------------------------------------
static const char *pick(int value, const char **names, int count) {
  return value >= 0 && value < count ? names[value] : "?";
}
#define PICK(value, names) pick((int)(value), names, (int)(sizeof(names) / sizeof(names[0])))

static const char *k_cycles[] = {"none", "sin", "square", "triangle", "sawtooth", "inversesawtooth", "noise"};
static const char *k_src[] = {"unset", "zero", "one", "dst_colour", "one_minus_dst_colour", "src_alpha",
                              "one_minus_src_alpha", "dst_alpha", "one_minus_dst_alpha", "src_alpha_saturate"};
static const char *k_dst[] = {"unset", "zero", "one", "src_colour", "one_minus_src_colour", "src_alpha",
                              "one_minus_src_alpha", "dst_alpha", "one_minus_dst_alpha"};
static const char *k_colours[] = {"unset", "identity_lighting", "identity", "entity", "one_minus_entity",
                                  "exact_vertex", "vertex", "one_minus_vertex", "wave", "diffuse_light",
                                  "fog", "constant"};
static const char *k_alphas[] = {"identity", "as_colour", "entity", "one_minus_entity", "vertex",
                                 "one_minus_vertex", "specular_light", "wave", "portal", "constant"};
static const char *k_coords[] = {"unset", "identity", "lightmap", "texture", "environment", "fog", "vector"};
static const char *k_moves[] = {"none", "transform", "turbulence", "scroll", "scale", "stretch", "rotate",
                                "entity_translate"};
static const char *k_fades[] = {"none", "colour", "colour_and_alpha", "alpha"};
static const char *k_deforms[] = {"none", "wave", "normals", "bulge", "move", "projection_shadow",
                                  "autosprite", "autosprite2"};
static const char *k_culls[] = {"front", "back", "none"};
static const char *k_fog_passes[] = {"none", "equal", "not_behind"};

static void num(float v) { printf("%.9g", (double)v); }
static void nums(const float *v, int count) {
  int i;
  for (i = 0; i < count; ++i) {
    printf(" ");
    num(v[i]);
  }
}
static void wave(const waveForm_t *w) {
  printf("%s", PICK(w->func, k_cycles));
  nums(&w->base, 1);
  nums(&w->amplitude, 1);
  nums(&w->phase, 1);
  nums(&w->frequency, 1);
}

static void layer(int index, const textureBundle_t *b) {
  int i, shown = b->numImageAnimations > 1 ? b->numImageAnimations : 1;
  printf("    layer %d:", index);
  if (b->numImageAnimations > 1) {
    printf(" animated %d at ", b->numImageAnimations);
    num(b->imageAnimationSpeed);
    printf(" fps");
  }
  for (i = 0; i < shown; ++i) {
    const image_t *im = b->image[i];
    if (!im) break;
    if (i == 0 && b->isVideoMap)
      printf(" video %s", im->imgName);
    else if (im == tr.whiteImage)
      printf(" white");
    else if (im == tr.lightmaps[0])
      printf(" lightmap");
    else if (im == tr.defaultImage)
      printf(" stand_in");
    else
      printf(" file %s %s%s%s", im->imgName, im->wrapClampMode == GL_CLAMP ? "clamp" : "repeat",
             im->mipmap ? "" : " no-mipmaps", im->allowPicmip ? "" : " no-picmip");
  }
  printf("; coords %s", PICK(b->tcGen, k_coords));
  if (b->tcGen == TCGEN_VECTOR)
    for (i = 0; i < 2; ++i) {
      printf(" (");
      nums(b->tcGenVectors[i], 3);
      printf(" )");
    }
  if (b->isLightmap) printf("; the lightmap layer");
  for (i = 0; i < b->numTexMods; ++i) {
    const texModInfo_t *m = &b->texMods[i];
    printf("; %s", PICK(m->type, k_moves));
    switch (m->type) {
      case TMOD_TRANSFORM:
        nums(m->matrix[0], 2);
        nums(m->matrix[1], 2);
        nums(m->translate, 2);
        break;
      case TMOD_TURBULENT:
        nums(&m->wave.base, 1);
        nums(&m->wave.amplitude, 1);
        nums(&m->wave.phase, 1);
        nums(&m->wave.frequency, 1);
        break;
      case TMOD_SCROLL:
        nums(m->scroll, 2);
        break;
      case TMOD_SCALE:
        nums(m->scale, 2);
        break;
      case TMOD_STRETCH:
        printf(" ");
        wave(&m->wave);
        break;
      case TMOD_ROTATE:
        nums(&m->rotateSpeed, 1);
        break;
      default:
        break;
    }
  }
  printf("\n");
}

static void stage(int index, const shaderStage_t *s, int two_layers) {
  unsigned bits = s->stateBits;
  printf("  stage %d%s:", index, s->active ? "" : " (no picture)");
  if (bits & (GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS))
    printf(" blend %s %s", PICK(bits & GLS_SRCBLEND_BITS, k_src), PICK((bits & GLS_DSTBLEND_BITS) >> 4, k_dst));
  else
    printf(" opaque");
  printf("%s", bits & GLS_DEPTHMASK_TRUE ? "; depth-write" : "; no-depth-write");
  if (bits & GLS_DEPTHFUNC_EQUAL) printf("; depth-equal");
  if (bits & GLS_DEPTHTEST_DISABLE) printf("; no-depth-test");
  if (bits & GLS_ATEST_GT_0) printf("; alpha-test above_0");
  if (bits & GLS_ATEST_LT_80) printf("; alpha-test below_128");
  if (bits & GLS_ATEST_GE_80) printf("; alpha-test from_128");
  if (s->isDetail) printf("; detail");
  printf("; colour %s", PICK(s->rgbGen, k_colours));
  if (s->rgbGen == CGEN_WAVEFORM) {
    printf(" ");
    wave(&s->rgbWave);
  }
  if (s->rgbGen == CGEN_CONST) printf(" %d %d %d", s->constantColor[0], s->constantColor[1], s->constantColor[2]);
  printf("; alpha %s", PICK(s->alphaGen, k_alphas));
  if (s->alphaGen == AGEN_WAVEFORM) {
    printf(" ");
    wave(&s->alphaWave);
  }
  if (s->alphaGen == AGEN_CONST) printf(" %d", s->constantColor[3]);
  if (s->adjustColorsForFog) printf("; fog-fade %s", PICK(s->adjustColorsForFog, k_fades));
  printf("\n");
  layer(0, &s->bundle[0]);
  if (two_layers) layer(1, &s->bundle[1]);
}

static void deform(const deformStage_t *d) {
  if (d->deformation >= DEFORM_TEXT0) {
    printf("  deform text %d\n", d->deformation - DEFORM_TEXT0);
    return;
  }
  printf("  deform %s", PICK(d->deformation, k_deforms));
  switch (d->deformation) {
    case DEFORM_WAVE:
      printf(" spread");
      nums(&d->deformationSpread, 1);
      printf(" ");
      wave(&d->deformationWave);
      break;
    case DEFORM_NORMALS:
      nums(&d->deformationWave.amplitude, 1);
      nums(&d->deformationWave.frequency, 1);
      break;
    case DEFORM_BULGE:
      nums(&d->bulgeWidth, 1);
      nums(&d->bulgeHeight, 1);
      nums(&d->bulgeSpeed, 1);
      break;
    case DEFORM_MOVE:
      nums(d->moveVector, 3);
      printf(" ");
      wave(&d->deformationWave);
      break;
    default:
      break;
  }
  printf("\n");
}

// The reader's working copy (`shader`, `stages`) still holds the material just finished.
static void material(const char *name, const shader_t *made) {
  int i;
  printf("material %s\n", name);
  if (made->defaultShader) {
    printf("  refused\n");
    return;
  }
  printf("  sort ");
  num(shader.sort);
  printf("; cull %s; passes %d; combine %s; fog-pass %s\n", PICK(shader.cullType, k_culls),
         shader.numUnfoggedPasses,
         shader.multitextureEnv == GL_MODULATE ? "modulate" : shader.multitextureEnv == GL_ADD ? "add" : "none",
         PICK(made->fogPass, k_fog_passes));
  if (shader.polygonOffset || shader.entityMergable || shader.noMipMaps || shader.noPicMip)
    printf("  flags%s%s%s%s\n", shader.polygonOffset ? " polygon-offset" : "",
           shader.entityMergable ? " entity-mergable" : "", shader.noMipMaps ? " no-mipmaps" : "",
           shader.noPicMip ? " no-picmip" : "");
  if (shader.surfaceFlags || shader.contentFlags)
    printf("  surface 0x%x; contents 0x%x\n", (unsigned)shader.surfaceFlags, (unsigned)shader.contentFlags);
  if (shader.isSky) {
    printf("  sky far %s; clouds ", shader.sky.outerbox[0] ? g_sky[0] : "-");
    num(shader.sky.cloudHeight);
    printf("; near %s\n", shader.sky.innerbox[0] ? g_sky[1] : "-");
  }
  if (shader.fogParms.depthForOpaque != 0 || shader.fogParms.color[0] != 0 || shader.fogParms.color[1] != 0 ||
      shader.fogParms.color[2] != 0) {
    printf("  fog");
    nums(shader.fogParms.color, 3);
    printf("; depth ");
    num(shader.fogParms.depthForOpaque);
    printf("\n");
  }
  if (shader.portalRange != 0) {
    printf("  portal-range ");
    num(shader.portalRange);
    printf("\n");
  }
  if (shader.clampTime != 0) {
    printf("  clamp-time ");
    num(shader.clampTime);
    printf("\n");
  }
  for (i = 0; i < shader.numDeforms; ++i) deform(&shader.deforms[i]);
  for (i = 0; i < shader.numUnfoggedPasses; ++i) stage(i, &stages[i], i == 0 && shader.multitextureEnv);
}

int main(int argc, char **argv) {
  static image_t white, lightmap, stand_in;
  const char *names = NULL;
  char line[4096];
  int i, join = 1, add = 1;
  FILE *f;
  g_scripts = calloc(argc, sizeof(char *));
  g_script_names = calloc(argc, sizeof(char *));
  for (i = 1; i < argc; ++i) {
    const char *slash;
    if (!strncmp(argv[i], "--names=", 8)) {
      names = argv[i] + 8;
    } else if (!strncmp(argv[i], "--pictures=", 11)) {
      read_list(argv[i] + 11, &g_pictures);
    } else if (!strncmp(argv[i], "--videos=", 9)) {
      read_list(argv[i] + 9, &g_videos);
    } else if (!strcmp(argv[i], "--no-join")) {
      join = 0;
    } else if (!strcmp(argv[i], "--no-add")) {
      add = 0;
    } else {
      slash = strrchr(argv[i], '/');
      g_scripts[g_script_count] = argv[i];
      g_script_names[g_script_count++] = strdup(slash ? slash + 1 : argv[i]);
    }
  }
  if (!names || !g_script_count) {
    fprintf(stderr, "original: usage: original --names=<file> [--pictures=<file>] [--videos=<file>] "
                    "[--no-join] [--no-add] <script.shader>...\n");
    return 2;
  }
  g_on.integer = 1;
  ri.Printf = ref_printf;
  ri.Error = ref_error;
  ri.Hunk_Alloc = hunk_alloc;
  ri.FS_ListFiles = list_files;
  ri.FS_FreeFileList = free_file_list;
  ri.FS_ReadFile = read_file;
  ri.FS_FreeFile = free_file;
  ri.CIN_PlayCinematic = play_video;
  backEndData[0] = calloc(1, sizeof(backEndData_t)); /* an empty list of drawing commands */
  tr.whiteImage = &white;
  tr.defaultImage = &stand_in;
  tr.lightmaps[0] = &lightmap;
  tr.numLightmaps = 1;
  glConfig.textureEnvAddAvailable = add;
  qglActiveTextureARB = join ? active_texture : NULL;
  if (setjmp(g_dropped)) {
    fprintf(stderr, "original: the scripts did not load\n");
    return 3;
  }
  R_InitShaders();

  f = fopen(names, "r");
  if (!f) {
    fprintf(stderr, "original: cannot open %s\n", names);
    return 2;
  }
  while (fgets(line, sizeof line, f)) {
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    if (!n) continue;
    g_sky[0][0] = g_sky[1][0] = 0;
    // The reader never clears its texture moves between materials, so a `tcMod` it cannot read
    // keeps whatever the material read before it left in that slot. Ours leaves such a step as a
    // move of no kind; cleared here, the original says the same.
    memset(texMods, 0, sizeof texMods);
    if (setjmp(g_dropped))
      printf("material %s\n  refused\n", line);
    else
      material(line, R_FindShader(line, 0, qtrue));
  }
  fclose(f);
  return 0;
}
