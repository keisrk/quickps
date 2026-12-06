#include "paperjs/paper.h"

namespace qps {
namespace {

const uint8_t kPaperFullBcData[] = {
#embed "paper-full.bc"
};

}  // namespace

const uint8_t* GetPaperBytecode(size_t* out_len) {
  if (out_len != nullptr) {
    *out_len = sizeof(kPaperFullBcData);
  }
  return kPaperFullBcData;
}

}  // namespace qps
