#include "paperjs/paper.h"

namespace qps {
namespace {

const uint8_t kPaperCoreEsmData[] = {
#embed "paper-core.esm" suffix(, 0x00) if_empty(0x00)
};

}  // namespace

const char* GetPaperSource(size_t* out_len) {
  if (out_len != nullptr) {
    *out_len = sizeof(kPaperCoreEsmData) - 1u;
  }
  return reinterpret_cast<const char*>(kPaperCoreEsmData);
}

}  // namespace qps
