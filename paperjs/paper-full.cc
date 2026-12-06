#include "paperjs/paper.h"

static const uint8_t paper_full_bc_data[] = {
#embed "paper-full.bc"
};

const uint8_t* paper_get_bytecode(size_t* out_len) {
  if (out_len != nullptr) {
    *out_len = sizeof(paper_full_bc_data);
  }
  return paper_full_bc_data;
}
