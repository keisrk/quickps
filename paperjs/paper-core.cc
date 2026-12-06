#include <paperjs/paper.h>

static const uint8_t paper_core_esm_data[] = {
#embed "paper-core.esm" suffix(, 0x00) if_empty(0x00)
};

const char* paper_get_source(size_t* out_len) {
  if (out_len != nullptr) {
    *out_len = sizeof(paper_core_esm_data) - 1u;
  }
  return reinterpret_cast<const char*>(paper_core_esm_data);
}
