// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE ORIGINAL'S SIDE OF THE PICTURE PARITY CHECK (a working-area tool, porting/README.md): built
// against the JPEG decoder Quake III Arena bundles (run.sh names its files), it decodes each file
// as the game's loader does (`renderer/tr_image.c`'s LoadJPG: the default settings, four bytes a
// pixel, alpha set to 255) and prints one line a file, `<path> <width> <height> <hash>`: the
// FNV-1a hash of the RGBA bytes, as `brush picture --out` prints it.
//
//   original <file.jpg>...  > theirs.txt
//
// A grey picture is printed as `<path> skipped`: the game's loader runs past its buffer on one.
// The decoder's memory and error hooks, which the game routes to its renderer, are stood in for
// here by malloc and exit.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jinclude.h"
#include "jpeglib.h"
#include "jmemsys.h"

// ---- what the decoder asks of the rest of the program ------------------------------------------
GLOBAL void *jpeg_get_small(j_common_ptr cinfo, size_t size) { return malloc(size); }
GLOBAL void jpeg_free_small(j_common_ptr cinfo, void *object, size_t size) { free(object); }
GLOBAL void FAR *jpeg_get_large(j_common_ptr cinfo, size_t size) { return malloc(size); }
GLOBAL void jpeg_free_large(j_common_ptr cinfo, void FAR *object, size_t size) { free(object); }
GLOBAL long jpeg_mem_available(j_common_ptr cinfo, long least, long most, long used) {
  return most;
}
GLOBAL void jpeg_open_backing_store(j_common_ptr cinfo, backing_store_ptr info, long bytes) {
  fprintf(stderr, "original: the decoder asked for a backing store\n");
  exit(3);
}
GLOBAL long jpeg_mem_init(j_common_ptr cinfo) { return 0; }
GLOBAL void jpeg_mem_term(j_common_ptr cinfo) {}

static const char *g_path;
static void error_exit(j_common_ptr cinfo) {
  fprintf(stderr, "original: %s: decoder error %d\n", g_path, cinfo->err->msg_code);
  exit(2);
}
static void emit_message(j_common_ptr cinfo, int level) {}
static void output_message(j_common_ptr cinfo) {}
static void format_message(j_common_ptr cinfo, char *buffer) { buffer[0] = 0; }
static void reset_error_mgr(j_common_ptr cinfo) {
  cinfo->err->num_warnings = 0;
  cinfo->err->msg_code = 0;
}
GLOBAL struct jpeg_error_mgr *jpeg_std_error(struct jpeg_error_mgr *err) {
  memset(err, 0, sizeof(*err));
  err->error_exit = error_exit;
  err->emit_message = emit_message;
  err->output_message = output_message;
  err->format_message = format_message;
  err->reset_error_mgr = reset_error_mgr;
  return err;
}

int main(int argc, char **argv) {
  int a;
  for (a = 1; a < argc; a++) {
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr jerr;
    unsigned char *in, *out;
    unsigned long long hash = 0xcbf29ce484222325ull;
    long size;
    size_t i, bytes;
    int stride;
    FILE *f = fopen(argv[a], "rb");
    g_path = argv[a];
    if (!f) {
      fprintf(stderr, "original: cannot open %s\n", argv[a]);
      return 2;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    in = malloc(size);
    if (fread(in, 1, size, f) != (size_t)size) return 2;
    fclose(f);

    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, in);
    (void)jpeg_read_header(&cinfo, TRUE);
    (void)jpeg_start_decompress(&cinfo);
    if (cinfo.output_components != 4) {
      printf("%s skipped\n", argv[a]);
      jpeg_destroy_decompress(&cinfo);
      free(in);
      continue;
    }
    stride = cinfo.output_width * cinfo.output_components;
    bytes = (size_t)stride * cinfo.output_height;
    out = malloc(bytes);
    while (cinfo.output_scanline < cinfo.output_height) {
      JSAMPROW row = out + (size_t)stride * cinfo.output_scanline;
      (void)jpeg_read_scanlines(&cinfo, &row, 1);
    }
    for (i = 3; i < bytes; i += 4) out[i] = 255;
    for (i = 0; i < bytes; i++) hash = (hash ^ out[i]) * 0x100000001b3ull;
    printf("%s %u %u %016llx\n", argv[a], cinfo.output_width, cinfo.output_height, hash);
    (void)jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    free(out);
    free(in);
  }
  return 0;
}
