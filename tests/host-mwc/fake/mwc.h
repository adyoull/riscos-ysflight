/* Host test: UnixLib's MWC call, which glibc doesn't have (the test defines it). */
#ifdef __cplusplus
extern "C" {
#endif
int pthread_mwc_default_np(int on);
#ifdef __cplusplus
}
#endif
