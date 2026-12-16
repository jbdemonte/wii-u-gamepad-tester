#include "sd_export.hpp"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <whb/sdcard.h>

namespace testpad {
namespace {
bool sdEnsureMounted(void*, bool& mountedByUs) {
    mountedByUs=false;
    // WHB retains its last path after unmount. Check that the volume
    // actually exists before deciding that it belongs to another owner.
    const char* current=WHBGetSdCardMountPath();
    struct stat info{};
    if(current && *current && stat((std::string("fs:")+current).c_str(),&info)==0 &&
       S_ISDIR(info.st_mode)) return true;
    if(!WHBMountSdCard()) return false;
    mountedByUs=true;
    const char* mounted=WHBGetSdCardMountPath();
    if(!mounted || !*mounted) {
        WHBUnmountSdCard();
        mountedByUs=false;
        return false;
    }
    return true;
}

const char* sdMountPath(void*) {
    const char* path=WHBGetSdCardMountPath();
    if(!path || !*path) return "";
    static std::string mountedPath;
    mountedPath=std::string("fs:")+path;
    return mountedPath.c_str();
}

bool sdExists(void*, const std::string& path) {
    struct stat info{};
    return stat(path.c_str(),&info)==0;
}

bool sdMakeDirectory(void*, const std::string& path) {
    if(mkdir(path.c_str(),0777)==0) return true;
    if(errno==EEXIST) {
        struct stat info{};
        return stat(path.c_str(),&info)==0 && S_ISDIR(info.st_mode);
    }
    return false;
}

diag::ConnectionController::CsvFileSystem::WriteResult sdWriteNewFile(
        void*, const std::string& path, const std::string& data, bool& incomplete) {
    incomplete=false;
    const int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0666);
    if(fd<0) {
        if(errno==EEXIST) return diag::ConnectionController::CsvFileSystem::WriteResult::Exists;
        return diag::ConnectionController::CsvFileSystem::WriteResult::Error;
    }
    incomplete=true; // Until every byte is written and closed successfully.
    std::size_t offset=0;
    while(offset<data.size()) {
        const ssize_t written=write(fd,data.data()+offset,data.size()-offset);
        if(written<=0) {
            if(written<0 && errno==EINTR) continue;
            close(fd);
            return diag::ConnectionController::CsvFileSystem::WriteResult::Error;
        }
        offset+=static_cast<std::size_t>(written);
    }
    if(close(fd)!=0) {
        return diag::ConnectionController::CsvFileSystem::WriteResult::Error;
    }
    incomplete=false;
    return diag::ConnectionController::CsvFileSystem::WriteResult::Created;
}

bool sdRemoveFile(void*, const std::string& path) {
    return remove(path.c_str())==0;
}

void sdUnmount(void*) {
    WHBUnmountSdCard();
}
} // namespace

diag::ConnectionController::CsvFileSystem makeSdCsvFileSystem() {
    diag::ConnectionController::CsvFileSystem fs;
    fs.ensureMounted=&sdEnsureMounted;
    fs.mountPath=&sdMountPath;
    fs.exists=&sdExists;
    fs.makeDirectory=&sdMakeDirectory;
    fs.writeNewFile=&sdWriteNewFile;
    fs.removeFile=&sdRemoveFile;
    fs.unmount=&sdUnmount;
    fs.read=[](void*,const std::string& path,std::string& data) {
        auto file=fopen(path.c_str(),"rb");
        if(!file) return false;
        char bytes[256];
        size_t n=fread(bytes,1,sizeof bytes,file);
        bool ok=n<sizeof bytes && !ferror(file);
        fclose(file);
        if(ok) data.assign(bytes,n);
        return ok;
    };
    fs.context=nullptr;
    return fs;
}
} // namespace testpad
