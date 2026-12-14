#include "types.h"

namespace moto {
const char* statusName(Status s) {
  switch (s) {
    case ST_OK: return "OK";
    case ST_TIMEOUT: return "TIMEOUT";
    case ST_NO_ECHO: return "NO_ECHO";
    case ST_ECHO_MISMATCH: return "ECHO_MISMATCH";
    case ST_BAD_LENGTH: return "BAD_LENGTH";
    case ST_BAD_CHECKSUM: return "BAD_CHECKSUM";
    case ST_BAD_FORMAT: return "BAD_FORMAT";
    case ST_BLOCKED: return "BLOCKED";
    case ST_LINE_FAULT: return "LINE_FAULT";
    case ST_ABORTED: return "ABORTED";
    case ST_NOT_CONNECTED: return "NOT_CONNECTED";
  }
  return "?";
}
}  // namespace moto
