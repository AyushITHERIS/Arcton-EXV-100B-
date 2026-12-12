/* Host-testable examples; compile this file with app sources and a test runner. */
#include <assert.h>
#include "profiles.h"
#include "superheat.h"
void arcton_test_superheat(void){float sh=0.0F;assert(superheat_calculate(4.0F,-2.0F,&sh)==ARCTON_OK);assert(sh==6.0F);}
void arcton_test_pt_interpolation(void){refrigerant_profile_t p={0};float t;p.point_count=2U;p.dew[0]=(pt_point_t){1.0F,-20.0F};p.dew[1]=(pt_point_t){3.0F,0.0F};p.bubble[0]=p.dew[0];p.bubble[1]=p.dew[1];assert(refrigerant_saturation_c(&p,SATURATION_DEW,2.0F,&t)==ARCTON_OK);assert(t==-10.0F);}
