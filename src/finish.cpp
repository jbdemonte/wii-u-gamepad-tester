#include "finish.hpp"
namespace testpad {
Folder::Folder(Storage& s):fs(s) {
    if(!s.ensureMounted || !s.mountPath || !s.exists || !s.makeDirectory || !s.unmount) {
        error="filesystem unavailable"; return;
    }
    if(!s.ensureMounted(s.context,mounted)) { error="mount failed"; return; }
    auto mount=s.mountPath(s.context);
    if(!mount || !*mount) { error="mount path unavailable"; return; }
    path=mount;
    while(path.size()>1 && path.back()=='/') path.pop_back();
    for(auto name:{"/wiiu","/gamepad-tester"}) {
        path+=name;
        if(!s.exists(s.context,path) && !s.makeDirectory(s.context,path)) {
            error="cannot create folder"; return;
        }
    }
}
Folder::~Folder() { if(mounted) fs.unmount(fs.context); }
static std::string content(unsigned bits) {
    return std::string("wiiu=")+(bits&1?"black":"white")+"\nwii="+(bits&2?"black":"white")+"\n";
}
void Finish::toggle(bool modern,uint64_t now) {
    if(modern) wiiu=!wiiu;
    else wii=!wii;
    deadline=now+1000;
    dirty=bits()!=saved;
}
void Finish::load(Storage& fs) {
    *this={};
    Folder dir(fs);
    std::string data;
    if(!dir.error.empty() || !fs.read || !fs.read(fs.context,dir.path+"/colors.txt",data)) return;
    for(unsigned i=0;i<4;i++) if(data==content(i)) {
        wiiu=i&1; wii=i&2; saved=i;
    }
}
void Finish::save(Storage& fs,uint64_t now,bool inMenu,bool measuring) {
    if(!dirty || measuring || (inMenu && now<deadline)) return;
    dirty=false;
    Folder dir(fs);
    if(!dir.error.empty() || !fs.writeNewFile || !fs.removeFile) return;
    auto path=dir.path+"/colors.txt";
    if(fs.exists(fs.context,path) && !fs.removeFile(fs.context,path)) return;
    bool partial=false;
    auto result=fs.writeNewFile(fs.context,path,content(bits()),partial);
    if(result==Storage::WriteResult::Created) saved=bits();
    else {
        saved=1;
        if(partial && result==Storage::WriteResult::Error) fs.removeFile(fs.context,path);
    }
}
}
