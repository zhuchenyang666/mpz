#pragma once
#include<iostream>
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


//小整数快速幂模
UINT32 QuickPowMod(UINT32 base, UINT32 exp, UINT32 mod);


//模拟计算机底层除法
UINT64 Div_Simulate_PC(UINT64 dividend, UINT64 divisor);
//模拟计算机底层模
UINT64 Mod_Simulate_PC(UINT64 dividend, UINT64 divisor);
//模拟计算机底层乘法
UINT64 Mul_Simulate_PC(UINT32 x, UINT32 y);

//模拟进位乘法
__forceinline void Mul64_128(UINT64 x, UINT64 y, UINT64& pLow, UINT64& pHigh)
{
	if (x == 0 || y == 0) { pLow = pHigh = 0; }
	else if (x == 1)
	{
		pLow = y;
		pHigh = 0;
	}
	else if (y == 1)
	{
		pLow = x;
		pHigh = 0;
	}
	else
	{
		//用我自己的思路 空间换时间效率 便于理解和调试
		UINT32 x_l = static_cast<UINT32>(x);
		UINT32 x_h = static_cast<UINT32>(x >> 32);
		UINT32 y_l = static_cast<UINT32>(y);
		UINT32 y_h = static_cast<UINT32>(y >> 32);
		//用加法模拟乘法
		UINT32 mul1[4]{ 0 };
		UINT32 mul2[4]{ 0 };
		UINT32 mulRes[4] = { 0 };
		UINT64 perMul = 0;
		UINT32 carry = 0;
		//乘数低位
		perMul = static_cast<UINT64> (x_l) * y_l;
		mul1[3] = static_cast<UINT32>(perMul);
		carry = static_cast<UINT32>(perMul >> 32);
		perMul = static_cast<UINT64> (x_h) * y_l + carry;
		mul1[2] = static_cast<UINT32>(perMul);
		carry = static_cast<UINT32>(perMul >> 32);
		mul1[1] = carry;

		//乘数高位
		perMul = static_cast<UINT64> (x_l) * y_h;
		mul2[2] = static_cast<UINT32>(perMul);
		carry = static_cast<UINT32>(perMul >> 32);
		perMul = static_cast<UINT64> (x_h) * y_h + carry;
		mul2[1] = static_cast<UINT32>(perMul);
		carry = static_cast<UINT32>(perMul >> 32);
		mul2[0] = carry;

		UINT64 perSum = 0;
		carry = 0;
		for (int i = 3; i >= 0; i--)
		{
			perSum = static_cast<UINT64>(mul1[i]) + mul2[i] + carry;
			mulRes[i] = static_cast<UINT32> (perSum);
			carry = static_cast<UINT32>(perMul >> 32);;
		}

		//拼接成最终的结果集
		pHigh = (static_cast<UINT64>(mulRes[0]) << 32) | mulRes[1];
		pLow = (static_cast<UINT64>(mulRes[2]) << 32) | mulRes[3];
	}

}

//判断两个数互质 即gcd(a,b) == 1 互为充要条件
UINT32 Is_Coprime(UINT32 a, UINT32 b);

//普通欧几里得求最大公约数 (递归版本 便于理解)
UINT32 GCD_EA_Recurve(UINT32 a, UINT32 b);

//普通欧几里得求最大公约数 (迭代版本 稍微难理解 但是效率极其高)
UINT32 GCD_EA(UINT32 a, UINT32 b);

//扩展欧几里得求最大公约数 间接求逆模 顺便还能判断两数是否互质 (递归版本 便于理解)
INT64 GCD_EEA_Recurve(INT64 a, INT64 b, INT64& x, INT64& y);

//扩展欧几里得求最大公约数 间接求逆模 顺便还能判断两数是否互质 (迭代版本 稍微难理解 但是效率极其高)
INT64 GCD_EEA(INT64 a, INT64 b, INT64& x, INT64& y);

//求逆元
//满足 ax%b == 1 求满足条件的最小正整数b
UINT32 Quick_InverseMod(UINT32 a, UINT32 b);

//模乘
UINT32 MulMod_Montgomery(UINT32 a, UINT32 b, UINT32 mod);

// 扩展欧几里得求模逆（仅适用于gcd(a,mod)=1）
UINT32 InverseMod_Forward(UINT32 a, UINT32 mod);
