#include "bl_game_root.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
int main(void)
{
    char root[]="/tmp/bl-root-XXXXXX",path[4096];
    assert(mkdtemp(root));
    assert(!bl_game_root_valid(root)&&bl_game_up_status(root)==0);
    snprintf(path,sizeof path,"%s/vampire",root);assert(!mkdir(path,0700));
    assert(!bl_game_root_valid(root));
    snprintf(path,sizeof path,"%s/vampire/pack000.vpk",root);
    FILE *base=fopen(path,"w");assert(base&&!fclose(base));
    assert(bl_game_root_valid(root));
    snprintf(path,sizeof path,"%s/unofficial_patch",root);assert(!mkdir(path,0700));
    assert(bl_game_up_status(root)==-1);
    snprintf(path,sizeof path,"%s/unofficial_patch/save",root);assert(!mkdir(path,0700));
    assert(bl_game_up_status(root)==-1);assert(!rmdir(path));
    snprintf(path,sizeof path,"%s/unofficial_patch/GameInfo.txt",root);
    FILE *f=fopen(path,"w");assert(f);fputs("test",f);assert(!fclose(f));
    assert(bl_game_up_status(root)==1);
    assert(!unlink(path));
    snprintf(path,sizeof path,"%s/unofficial_patch",root);assert(!rmdir(path));
    snprintf(path,sizeof path,"%s/vampire/pack000.vpk",root);assert(!unlink(path));
    snprintf(path,sizeof path,"%s/vampire",root);assert(!rmdir(path));
    assert(!rmdir(root));
    puts("game root and UP detection: OK");
}
