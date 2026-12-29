#include "bl_python_files.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
static char root[]="/tmp/bl-python-XXXXXX", path[4096];
static void set(const char *s) { assert(snprintf(path,sizeof path,"%s/%s",root,s)>0); }
static void dir(const char *s) { set(s); assert(!mkdir(path,0700)); }
static void file(const char *s) { set(s); FILE *f=fopen(path,"w"); assert(f && !fclose(f)); }
static void remove_file(const char *s) { set(s); assert(!unlink(path)); }
static void remove_dir(const char *s) { set(s); assert(!rmdir(path)); }
int main(void) {
    assert(mkdtemp(root));
    dir("Vampire");dir("Vampire/Python");dir("Vampire/Python/lib");
    file("Vampire/Python/lib/Helper.py");file("Vampire/Python/lib/cache.pyc");
    dir("Unofficial_Patch");dir("Unofficial_Patch/python");dir("Unofficial_Patch/python/lib");
    set("Unofficial_Patch/python/lib/helper.py");
    assert(bl_python_base_fallback(root,path,sizeof path));
    assert(!strncasecmp(path+strlen(root),"/Vampire/Python/lib/Helper.py",strlen("/Vampire/Python/lib/Helper.py")));
    file("Unofficial_Patch/python/lib/helper.py");
    set("Vampire/Python/lib/Helper.py");
    assert(bl_python_mod_prefer(root,path,sizeof path));
    assert(strstr(path,"/Unofficial_Patch/python/lib/helper.py"));
    set("Vampire/Python/lib/Helper.pyc");
    assert(bl_python_mod_prefer(root,path,sizeof path));
    assert(strstr(path,"/Unofficial_Patch/python/lib/Helper.pyc"));
    set("Vampire/Python/lib/cache.pyc");
    assert(!bl_python_mod_prefer(root,path,sizeof path));
    set("Unofficial_Patch/python/lib/helper.py");
    assert(!bl_python_base_fallback(root,path,sizeof path));
    dir("Unofficial_Patch/python/zvtool");
    file("Unofficial_Patch/python/zvtool/__init__.py");
    file("Unofficial_Patch/python/zvtool/zvtool.py");
    set("Vampire/Python/zvtool");
    assert(bl_python_mod_prefer(root,path,sizeof path));
    assert(strstr(path,"/Unofficial_Patch/python/zvtool"));
    set("Vampire/Python/zvtool/__init__.py");
    assert(bl_python_mod_prefer(root,path,sizeof path));
    set("Vampire/Python/zvtool/zvtool.py");
    assert(bl_python_mod_prefer(root,path,sizeof path));
    remove_file("Unofficial_Patch/python/zvtool/__init__.py");
    remove_file("Unofficial_Patch/python/zvtool/zvtool.py");
    remove_dir("Unofficial_Patch/python/zvtool");
    remove_file("Unofficial_Patch/python/lib/helper.py");
    file("Unofficial_Patch/python/lib/helper.pyc");
    set("Unofficial_Patch/python/lib/helper.py");
    assert(!bl_python_base_fallback(root,path,sizeof path));
    remove_file("Unofficial_Patch/python/lib/helper.pyc");
    set("Unofficial_Patch/python/lib/cache.pyc");
    assert(!bl_python_base_fallback(root,path,sizeof path));
    set("Unofficial_Patch/cfg/config.cfg");
    assert(!bl_python_base_fallback(root,path,sizeof path));
    remove_dir("Unofficial_Patch/python/lib");
    assert(bl_python_path(root,path));
    assert(bl_python_base_fallback(root,path,sizeof path));
    remove_dir("Unofficial_Patch/python");remove_dir("Unofficial_Patch");
    remove_file("Vampire/Python/lib/Helper.py");remove_file("Vampire/Python/lib/cache.pyc");
    remove_dir("Vampire/Python/lib");remove_dir("Vampire/Python");remove_dir("Vampire");assert(!rmdir(root));
    puts("Python mod source fallback, case handling and bytecode precedence: OK");
}
