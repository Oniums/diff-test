#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "HPatch/patch.h"

// Simple host example: apply compressed or uncompressed HPatch diff
// Files: old.bin, output.bin (diff), new_out.bin

static int file_size(FILE* f, long* out_size){
    if (fseek(f,0,SEEK_END)!=0) return 0;
    long s=ftell(f);
    if (s<0) return 0;
    *out_size=s;
    rewind(f);
    return 1;
}

int main(void){
    const char* old_path = "old.bin";
    const char* diff_path = "output.bin";
    const char* new_path = "new_out.bin";

    FILE* fold = fopen(old_path,"rb");
    if (!fold){ perror("open old.bin"); return 2; }
    FILE* fdiff = fopen(diff_path,"rb");
    if (!fdiff){ perror("open output.bin"); fclose(fold); return 3; }

    long old_size, diff_size;
    if (!file_size(fold,&old_size)){ fprintf(stderr,"could not stat old.bin\n"); fclose(fold); fclose(fdiff); return 4; }
    if (!file_size(fdiff,&diff_size)){ fprintf(stderr,"could not stat output.bin\n"); fclose(fold); fclose(fdiff); return 5; }

    unsigned char* oldBuf = malloc((size_t)old_size);
    unsigned char* diffBuf = malloc((size_t)diff_size);
    if (!oldBuf || !diffBuf){ fprintf(stderr,"malloc failed\n"); fclose(fold); fclose(fdiff); free(oldBuf); free(diffBuf); return 6; }

    if (fread(oldBuf,1,(size_t)old_size,fold)!=(size_t)old_size){ fprintf(stderr,"read old.bin failed\n"); fclose(fold); fclose(fdiff); free(oldBuf); free(diffBuf); return 7; }
    if (fread(diffBuf,1,(size_t)diff_size,fdiff)!=(size_t)diff_size){ fprintf(stderr,"read output.bin failed\n"); fclose(fold); fclose(fdiff); free(oldBuf); free(diffBuf); return 8; }
    fclose(fold); fclose(fdiff);

    // get diff info
    hpatch_compressedDiffInfo diffInfo;
    hpatch_TStreamInput diffStream;
    mem_as_hStreamInput(&diffStream,diffBuf,diffBuf+diff_size);
    if (!getCompressedDiffInfo(&diffInfo,&diffStream)){
        fprintf(stderr,"getCompressedDiffInfo failed\n"); free(oldBuf); free(diffBuf); return 9; }

    printf("diff compressType='%s' newSize=%llu oldSize=%llu compressedCount=%u stepMemSize=%zu\n",
           diffInfo.compressType,(unsigned long long)diffInfo.newDataSize,(unsigned long long)diffInfo.oldDataSize,diffInfo.compressedCount,(size_t)diffInfo.compressedCount);

    // allocate output buffer
    unsigned char* newBuf = malloc((size_t)diffInfo.newDataSize);
    if (!newBuf){ fprintf(stderr,"alloc newBuf failed\n"); free(oldBuf); free(diffBuf); return 10; }

    // prepare streams
    hpatch_TStreamOutput outNew;
    hpatch_TStreamInput oldStream;
    mem_as_hStreamOutput(&outNew,newBuf,newBuf+diffInfo.newDataSize);
    mem_as_hStreamInput(&oldStream,oldBuf,oldBuf+old_size);

    // if there's compressed data, need a decompress plugin; try null (works if uncompressed)
    hpatch_TDecompress* decPlugin = NULL;

    // temp cache
    size_t temp_cache_size = 1024*64; // 64KB
    unsigned char* temp_cache = malloc(temp_cache_size);
    if (!temp_cache){ fprintf(stderr,"alloc temp_cache failed\n"); free(oldBuf); free(diffBuf); free(newBuf); return 11; }

    int ok = 0;
    if (diffInfo.compressedCount==0){
        if (!patch_stream_with_cache(&outNew,&oldStream,&diffStream,temp_cache,temp_cache+temp_cache_size)){
            fprintf(stderr,"patch_stream_with_cache failed\n"); ok = 12;
        }else ok = 0;
    }else{
        if (!patch_decompress_with_cache(&outNew,&oldStream,&diffStream,decPlugin,temp_cache,temp_cache+temp_cache_size)){
            fprintf(stderr,"patch_decompress_with_cache failed (need decompress plugin)\n"); ok = 13;
        }else ok = 0;
    }

    if (ok==0){
        FILE* fnew = fopen(new_path,"wb");
        if (!fnew){ perror("open new_out.bin"); ok = 14; }
        else{
            if (fwrite(newBuf,1,(size_t)diffInfo.newDataSize,fnew)!=(size_t)diffInfo.newDataSize){ perror("write new_out.bin"); ok = 15; }
            fclose(fnew);
        }
    }

    free(temp_cache);
    free(oldBuf);
    free(diffBuf);
    free(newBuf);

    return ok;
}
