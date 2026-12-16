#pragma once
// Console adapter for the portable CSV exporter. Uses libwut's
// WHB SD card mount helpers on demand and only mounts/unmounts what it needs.
#include "connection.hpp"

namespace testpad {
diag::ConnectionController::CsvFileSystem makeSdCsvFileSystem();
}
