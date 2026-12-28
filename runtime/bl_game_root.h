#pragma once
#include "bl_path_case.h"
#include <sys/stat.h>

// Resolve only data explicitly present in the user's game installation.
static inline int bl_game_item(const char *root,const char *item,int directory)
{
    char path[4096];struct stat st;
    int n=snprintf(path,sizeof path,"%s/%s",root,item);
    if(n<0||(size_t)n>=sizeof path||!bl_resolve_path_case(path,strlen(root))||stat(path,&st))
        return 0;
    return directory?S_ISDIR(st.st_mode):S_ISREG(st.st_mode);
}
static inline int bl_game_tree_nonempty(const char *root,const char *item)
{
    char path[4096];
    int n=snprintf(path,sizeof path,"%s/%s",root,item);
    if(n<0||(size_t)n>=sizeof path||!bl_resolve_path_case(path,strlen(root)))return 0;
    DIR *dir=opendir(path);if(!dir)return 0;
    struct dirent *entry;int found=0;
    while((entry=readdir(dir)))if(entry->d_name[0]!='.'){found=1;break;}
    closedir(dir);return found;
}
static inline int bl_game_root_valid(const char *root)
{
    return bl_game_tree_nonempty(root,"Vampire");
}
// 0: absent, 1: usable mod tree, -1: directory exists but no recognisable mod data.
// Save overlays alone must never be treated as an installed patch.
static inline int bl_game_up_status(const char *root)
{
    if(!bl_game_item(root,"Unofficial_Patch",1))return 0;
    if(bl_game_item(root,"Unofficial_Patch/gameinfo.txt",0)||
       bl_game_tree_nonempty(root,"Unofficial_Patch/maps")||
       bl_game_tree_nonempty(root,"Unofficial_Patch/materials")||
       bl_game_tree_nonempty(root,"Unofficial_Patch/python")||
       bl_game_item(root,"Unofficial_Patch/cfg/autoexec.cfg",0)||
       bl_game_item(root,"Unofficial_Patch/cfg/skill.cfg",0))
        return 1;
    return -1;
}
