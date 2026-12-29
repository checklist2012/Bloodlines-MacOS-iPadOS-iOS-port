#pragma once
#include "bl_path_case.h"

// The game's Python imports loose files through the Windows CRT, not Source's
// mod-aware filesystem. Only fall back for missing source scripts/directories.
// Never substitute bytecode, overwrite a mod script or redirect a write.
static inline int bl_python_path(const char *root, const char *path)
{
    size_t n = strlen(root);
    if (strncmp(root,path,n) || path[n] != '/') return 0;
    const char *mod = path+n+1;
    const char *slash = strchr(mod,'/');
    if (!slash) return 0;
    if ((slash-mod != 7 || strncasecmp(mod,"Vampire",7)) &&
        (slash-mod != 16 || strncasecmp(mod,"Unofficial_Patch",16))) return 0;
    return !strncasecmp(slash,"/python",7) && (slash[7]=='/' || !slash[7]);
}

// The active mod takes precedence for loose Python imports, even when the
// original executable asks the CRT to open a path under Vampire/python.
// A base cached file must not hide a newer mod source file. Do not modify
// files, synthesize scripts, or redirect unrelated resources.
static inline int bl_python_mod_prefer(const char *root, char *path, size_t cap)
{
    if (!bl_python_path(root,path)) return 0;
    const char *rel=path+strlen(root);
    static const char prefix[]="/Vampire/python/";
    if (strncasecmp(rel,prefix,sizeof prefix-1)) return 0;
    size_t len=strlen(path);
    int source=len>=3 && !strcasecmp(path+len-3,".py");
    int cached=len>=4 && (!strcasecmp(path+len-4,".pyc") || !strcasecmp(path+len-4,".pyo"));
    // Python checks package directories before looking for __init__.py.
    // Do not redirect arbitrary non-Python files.
    char mod[4096];
    int n=snprintf(mod,sizeof mod,"%s/Unofficial_Patch/python/%s",root,rel+sizeof prefix-1);
    if(n<0 || (size_t)n>=sizeof mod || (size_t)n>=cap || !bl_resolve_path_case(mod,strlen(root))) return 0;
    struct stat st;
    if (!lstat(mod,&st)) {
        if (S_ISDIR(st.st_mode)) {
            if (source || cached) return 0;
        } else if (!S_ISREG(st.st_mode) || (!source && !cached)) return 0;
    } else {
        if (errno!=ENOENT || !cached) return 0;
        // Redirect the cache probe to its absent UP counterpart so Python
        // imports the UP source instead of stale base bytecode.
        char source_path[4096];
        memcpy(source_path,mod,(size_t)n+1);
        source_path[n-1]=0;
        if (!bl_resolve_path_case(source_path,strlen(root)) || stat(source_path,&st) || !S_ISREG(st.st_mode)) return 0;
    }
    memcpy(path,mod,(size_t)n+1);
    return 1;
}

// Return 1 only when a missing UP path is replaced with an existing base path.
// Caller has already applied the generic case-insensitive Windows resolver.
static inline int bl_python_base_fallback(const char *root, char *path, size_t cap)
{
    if (!bl_python_path(root,path)) return 0;
    const char *rel=path+strlen(root);
    static const char prefix[]="/Unofficial_Patch/python";
    if (strncasecmp(rel,prefix,sizeof prefix-1) ||
        (rel[sizeof prefix-1] && rel[sizeof prefix-1]!='/')) return 0;
    struct stat st;
    // A mod entry, including an unreadable or dangling symlink, must win.
    if (!lstat(path,&st) || errno!=ENOENT) return 0;
    // If UP distributes bytecode without source, do not shadow it with a base .py.
    size_t plen=strlen(path);
    if (plen>=3 && !strcasecmp(path+plen-3,".py")) {
        char cached[4096];
        if (plen+2>sizeof cached) return 0;
        for (const char *ext="co"; *ext; ext++) {
            memcpy(cached,path,plen);
            cached[plen]=*ext; cached[plen+1]=0;
            if (!bl_resolve_path_case(cached,strlen(root))) return 0;
            if (!lstat(cached,&st) || errno!=ENOENT) return 0;
        }
    }
    const char *tail=rel+sizeof prefix-1;
    char base[4096];
    int n=snprintf(base,sizeof base,"%s/Vampire/python%s",root,tail);
    if(n<0 || (size_t)n>=sizeof base || (size_t)n>=cap ||
       !bl_resolve_path_case(base,strlen(root)) || stat(base,&st)) return 0;
    size_t len=strlen(base);
    if (!S_ISDIR(st.st_mode) &&
        (!S_ISREG(st.st_mode) || len<3 || strcasecmp(base+len-3,".py"))) return 0;
    memcpy(path,base,len+1);
    return 1;
}
