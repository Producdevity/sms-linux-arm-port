/* Force-included after sms-pc-port's port_compat.h. */
#ifndef SUNSHINE_COMPAT_H
#define SUNSHINE_COMPAT_H
#ifdef __cplusplus
extern "C" {
#endif
/* Retail bytes that stay big-endian; the game's other vertex arrays are in host order. */
void GXPC_AddBigEndianRange(const void* base, unsigned long bytes);
#ifdef __cplusplus
}
#endif
#endif
