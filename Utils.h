#pragma once
#include<string>
//用预处理宏 隔绝重复定义别名
#ifndef _BYTE_DEFINED
typedef unsigned char BYTE;
#define _BYTE_DEFINED  // 标记已定义，避免重复
#endif

#ifndef _UINT8_DEFINED
typedef unsigned char UINT8;
#define _UINT8_DEFINED
#endif

#ifndef _UINT32_DEFINED
typedef unsigned int UINT32;
#define _UINT32_DEFINED
#endif

#ifndef _INT64_DEFINED
typedef long long INT64;
#define _INT64_DEFINED
#endif

#ifndef _UINT64_DEFINED
typedef unsigned long long UINT64;
#define _UINT64_DEFINED
#endif

#define NULL 0

void Bytes_Xor(const BYTE* A, const BYTE* B, BYTE* C, int size);

//16进制通用适配与2,8,10进制的转换,向下兼容
//cu表示压缩转换存储,u表示非压缩转换存储
void hexs_ascs_cu(const char* src, size_t srcSize, char* dst);
char hex_asc_single_u(char hex);

char asc_hex_single_u(char asc);
void ascs_hexs_cu(const char* src, size_t srcSize, char* dst);

char asc_dec_single_u(char asc);
void ascs_decs_u(const char* src, size_t srcSize, char* dst);

UINT64 BCD_UINT_U(const BYTE* bcds, int size);

void UINT_BCD_U(UINT64 uNum, BYTE* dst, int decSize);

//获取字节的若干低比特位
BYTE GetLowBit(BYTE A, BYTE lowNum);

//获取字节的若干高比特位
BYTE GetHighBit(BYTE A, BYTE highNum);

//拼接高字节的低比特位 与 低字节的高比特位
BYTE BitJoint(BYTE hChar, int hLowNum, BYTE lChar, int lHighNum);

UINT64 Max(const UINT64& x, const UINT64& y);
UINT64 Min(const UINT64& x, const UINT64& y);

//将无符号数转std::string
std::string toString(UINT64 uVal, int base = 10, bool uppercase = true);

std::string toUpper(const std::string& s);

std::string toLower(const std::string& s);

bool CheckNumString(const std::string& numStr, int base = 10);