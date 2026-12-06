#ifndef QUICKPS_PAPERJS_PAPER_H_
#define QUICKPS_PAPERJS_PAPER_H_

#include <stddef.h>
#include <stdint.h>

namespace qps {

const uint8_t* GetPaperBytecode(size_t* out_len);
const char* GetPaperSource(size_t* out_len);

}  // namespace qps

#endif  // QUICKPS_PAPERJS_PAPER_H_
