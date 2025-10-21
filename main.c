#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "HPatchLite/hpatch_lite.h"

// Simple PC example: apply patch.bin to old.bin -> new_out.bin using HPatchLite

typedef struct {
	FILE* patch_file;
	FILE* old_file;
	FILE* new_file; // temp file for writing
} file_ctx_t;

// read_diff: read up to *data_size bytes from patch stream (sequence read)
static hpi_BOOL diff_read(hpi_TInputStreamHandle inputStream, hpi_byte* out_data, hpi_size_t* data_size){
	file_ctx_t* ctx = (file_ctx_t*)inputStream;
	if (!ctx || !ctx->patch_file) return hpi_FALSE;
	size_t want = (size_t)(*data_size);
	if (want==0) return hpi_TRUE;
	size_t got = fread(out_data,1,want, ctx->patch_file);
	*data_size = (hpi_size_t)got;
	if (ferror(ctx->patch_file)) return hpi_FALSE;
	// Note: return hpi_TRUE even when got==0 (EOF) - caller treats len==0 as EOF
	return hpi_TRUE;
}

// read_old: read old data at given position
static hpi_BOOL cb_read_old(struct hpatchi_listener_t* listener, hpi_pos_t read_from_pos, hpi_byte* out_data, hpi_size_t data_size){
	if (!listener) return hpi_FALSE;
	file_ctx_t* ctx = (file_ctx_t*)listener->diff_data; // we stored full context here
	if (!ctx || !ctx->old_file) return hpi_FALSE;
	if (fseek(ctx->old_file, (long)read_from_pos, SEEK_SET) != 0) return hpi_FALSE;
	size_t want = (size_t)data_size;
	size_t got = fread(out_data,1,want, ctx->old_file);
	return (got==want) ? hpi_TRUE : hpi_FALSE;
}

// write_new: append sequence data to temp output
static hpi_BOOL cb_write_new(struct hpatchi_listener_t* listener, const hpi_byte* data, hpi_size_t data_size){
	if (!listener) return hpi_FALSE;
	file_ctx_t* ctx = (file_ctx_t*)listener->diff_data;
	if (!ctx || !ctx->new_file) return hpi_FALSE;
	size_t want = (size_t)data_size;
	size_t wrote = fwrite(data,1,want, ctx->new_file);
	if (wrote!=want) return hpi_FALSE;
	return hpi_TRUE;
}

int main(void){
	const char* old_path = "old.bin";
	const char* patch_path = "patch.lite";
	const char* out_path = "new_out.bin";
	const char* out_tmp = "new_out.bin.tmp";

	file_ctx_t ctx;
	memset(&ctx,0,sizeof(ctx));

	ctx.old_file = fopen(old_path, "rb");
	if (!ctx.old_file){ fprintf(stderr, "open old file failed: %s\n", old_path); return 1; }
	ctx.patch_file = fopen(patch_path, "rb");
	if (!ctx.patch_file){ fprintf(stderr, "open patch file failed: %s\n", patch_path); fclose(ctx.old_file); return 2; }
	ctx.new_file = fopen(out_tmp, "wb+");
	if (!ctx.new_file){ fprintf(stderr, "open temp out failed: %s\n", out_tmp); fclose(ctx.old_file); fclose(ctx.patch_file); return 3; }

	// prepare listener
	hpatchi_listener_t listener;
	memset(&listener,0,sizeof(listener));
	listener.diff_data = &ctx; // both diff read and old/new callbacks can access files through this
	listener.read_diff = diff_read;
	listener.read_old = cb_read_old;
	listener.write_new = cb_write_new;

	// read header
	hpi_compressType compressType;
	hpi_pos_t newSize, uncompressSize;
	if (!hpatch_lite_open(&ctx, diff_read, &compressType, &newSize, &uncompressSize)){
		fprintf(stderr, "hpatch_lite_open failed\n");
		fclose(ctx.old_file); fclose(ctx.patch_file); fclose(ctx.new_file); return 4;
	}
	if (compressType != hpi_compressType_no){
		fprintf(stderr, "compressed patch not supported in this example (type=%d)\n", (int)compressType);
		fclose(ctx.old_file); fclose(ctx.patch_file); fclose(ctx.new_file); return 5;
	}

	// allocate temp cache (adjust size as needed)
	const size_t cache_size = 2048;
	hpi_byte* temp_cache = (hpi_byte*)malloc(cache_size);
	if (!temp_cache){ fprintf(stderr, "malloc temp cache failed\n"); fclose(ctx.old_file); fclose(ctx.patch_file); fclose(ctx.new_file); return 6; }

	// perform patch
	int rc = 0;
	if (!hpatch_lite_patch(&listener, newSize, temp_cache, (hpi_size_t)cache_size)){
		fprintf(stderr, "hpatch_lite_patch failed\n");
		rc = 7;
	}else{
		// flush and rename tmp -> out
		fflush(ctx.new_file);
		fclose(ctx.new_file); ctx.new_file = NULL;
		if (rename(out_tmp, out_path) != 0){
			perror("rename");
			rc = 8;
		}else{
			printf("patch applied successfully -> %s\n", out_path);
		}
	}

	if (ctx.new_file) fclose(ctx.new_file);
	if (ctx.old_file) fclose(ctx.old_file);
	if (ctx.patch_file) fclose(ctx.patch_file);
	free(temp_cache);
	return rc;
}