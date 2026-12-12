#include "tmc2209_protocol.h"
uint8_t tmc2209_crc(const uint8_t *data,size_t length)
{
    uint8_t crc=0U; size_t i;
    if(data==NULL) { return 0U; }
    for(i=0U;i<length;++i) {
        unsigned bit; uint8_t byte=data[i];
        for(bit=0U;bit<8U;++bit) {
            bool feedback=((crc>>7U)^(byte&1U))!=0U;
            crc=(uint8_t)(crc<<1U);
            if(feedback) { crc^=0x07U; }
            byte>>=1U;
        }
    }
    return crc;
}
arcton_status_t tmc2209_read_request(uint8_t slave,uint8_t reg,uint8_t out[4])
{
    if(out==NULL || slave>3U || reg>0x7FU) { return ARCTON_E_INVALID; }
    out[0]=0x05U; out[1]=slave; out[2]=reg; out[3]=tmc2209_crc(out,3U);
    return ARCTON_OK;
}
arcton_status_t tmc2209_write_request(uint8_t slave,uint8_t reg,uint32_t value,uint8_t out[8])
{
    if(out==NULL || slave>3U || reg>0x7FU) { return ARCTON_E_INVALID; }
    out[0]=0x05U; out[1]=slave; out[2]=(uint8_t)(reg|0x80U);
    out[3]=(uint8_t)(value>>24U); out[4]=(uint8_t)(value>>16U);
    out[5]=(uint8_t)(value>>8U); out[6]=(uint8_t)value;
    out[7]=tmc2209_crc(out,7U); return ARCTON_OK;
}
arcton_status_t tmc2209_read_reply(uint8_t reg,const uint8_t *frame,size_t length,uint32_t *value)
{
    if(frame==NULL || value==NULL || length!=8U || reg>0x7FU) { return ARCTON_E_INVALID; }
    if(frame[0]!=0x05U || frame[1]!=0xFFU || frame[2]!=reg) { return ARCTON_E_IO; }
    if(tmc2209_crc(frame,7U)!=frame[7]) { return ARCTON_E_CRC; }
    *value=((uint32_t)frame[3]<<24U)|((uint32_t)frame[4]<<16U)|
           ((uint32_t)frame[5]<<8U)|frame[6];
    return ARCTON_OK;
}
bool tmc2209_write_count_matches(uint8_t before,uint8_t after,uint8_t writes)
{
    return writes!=0U && (uint8_t)(after-before)==writes;
}
