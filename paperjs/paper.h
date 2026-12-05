#ifndef PAPER_H_
#define PAPER_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

const uint8_t *paper_get_bytecode(size_t *out_len);
const char *paper_get_source(size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* PAPER_H_ */
