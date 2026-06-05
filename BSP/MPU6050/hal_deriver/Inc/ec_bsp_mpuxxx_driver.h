#ifndef __EC_BSP_MPUXXX_DRIVER_H__
#define __EC_BSP_MPUXXX_DRIVER_H__

/**
* pf 函数指针
*/

typedef struct
{
    uint8_t (*pfinit)(void);
    uint8_t (*pfdeinit)(void);
    uint8_t (*pfreadReg)(void);
    uint8_t (*pfWriteReg)(void);


}iic_driver_interface_t;


typedef struct
{

}bsp_mpuXXX_driver_t;


#endif /* __EC_BSP_MPUXXX_DRIVER_H__ */