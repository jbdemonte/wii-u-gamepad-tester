#pragma once
#include "connection.hpp"
namespace testpad {
using Storage=diag::ConnectionController::CsvFileSystem;
struct Folder {
    Storage& fs;
    bool mounted=false;
    std::string path,error;
    explicit Folder(Storage&);
    ~Folder();
};
struct Finish {
    bool wiiu=true,wii=false;
    unsigned saved=1;
    uint64_t deadline=0;
    bool dirty=false;
    unsigned bits() const { return wiiu+2*wii; }
    void toggle(bool modern,uint64_t now);
    void load(Storage&);
    void save(Storage&,uint64_t now,bool inMenu,bool measuring);
};
}
