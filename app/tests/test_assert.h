#ifndef ARCTON_TEST_ASSERT_H
#define ARCTON_TEST_ASSERT_H
#include <stdio.h>
#include <stdlib.h>
/* Deterministic console failure, never a Windows CRT assertion dialog. */
#undef assert
#define assert(x) do { if(!(x)) { \
    (void)fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#x); \
    exit(EXIT_FAILURE); } } while(0)
#endif
