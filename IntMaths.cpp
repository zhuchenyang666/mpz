#include "IntMaths.h"
#include <stack>
#include<vector>
#include<stdexcept>
//小整数快速幂模
UINT32 QuickPowMod(UINT32 base, UINT32 exp, UINT32 mod)
{
	UINT64 res = 1;
	UINT64 base_64 = static_cast<UINT64>(base);
	while (exp)
	{
		if (exp % 2 == 1) { res = base_64 * res % mod; }
		base_64 = base_64 * base_64 % mod;
		exp >>= 1;
	}
	return static_cast<UINT32>(res);
}

UINT64 Div_Simulate_PC(UINT64 dividend, UINT64 divisor)
{
	if (divisor == 0) { throw std::logic_error("Divisor could not be zero!"); }
	if (dividend < divisor) { return 0; }
	if (dividend == divisor) { return 1; }

	UINT64 r = dividend;
	UINT64 q = 0;
	UINT32 shift = 0;
	do
	{
		divisor <<= 1;
		shift++;
	} while (r > divisor);

	while (shift)
	{
		divisor >>= 1;
		//够商1 跟新余数
		if (r >= divisor)
		{
			q = (q << 1) + 1;
			r = r - divisor;
		}
		//不够商0 保持余数
		else
		{
			q = (q << 1) + 0;
		}
		shift--;
	}
	return q;
}

UINT64 Mod_Simulate_PC(UINT64 dividend, UINT64 divisor)
{
	if (divisor == 0) { throw std::logic_error("Divisor could not be zero!"); }
	if (dividend < divisor) { return dividend; }
	if (dividend == divisor) { return 0; }
	UINT64 q = 0;
	UINT64 r = dividend;
	UINT32 shift = 0;

	while (divisor < r)
	{
		divisor <<= 1;
		shift++;
	}
	while (shift)
	{
		divisor >>= 1;
		if (r >= divisor)
		{
			q = (q << 1) + 1;
			r = r - divisor;
		}
		else
		{
			q = (q << 1) + 1;
		}
		shift--;
	}
	return r;
}

UINT64 Mul_Simulate_PC(UINT32 x, UINT32 y)
{
	if (x == 0 || y == 0) { return 0; }
	if (x == 1) { return y; }
	if (y == 1) { return x; }
	UINT64 x_64 = static_cast<UINT64>(x);
	UINT64 y_64 = static_cast<UINT64>(y);
	UINT64 addRes = 0;
	UINT32 shift = 0;
	while (y_64)
	{
		if (y_64 & 1) { addRes += x_64 << shift; }
		y_64 >>= 1;
		shift += 1;
	}
	return addRes;
}

UINT32 Is_Coprime(UINT32 a, UINT32 b)
{
	return GCD_EA(a, b) == 1;
}

//普通欧几里得求最大公约数
UINT32 GCD_EA_Recurve(UINT32 a, UINT32 b)
{
	if (a == 0) { return b; }
	if (b == 0) { return a; }
	return GCD_EA_Recurve(b, a % b);
}

//普通欧几里得求最大公约数
UINT32 GCD_EA(UINT32 a, UINT32 b)
{
	UINT32 r = 0;
	while (b != 0)
	{
		r = a % b;
		a = b;
		b = r;
	}
	return a;
}

//扩展欧几里得求最大公约数 间接求逆模
//a,b不会为负数 , 但是x,y在期间可能为负数 所以传递的是UINT32 扩展为INT64避免负数溢出问题
INT64 GCD_EEA_Recurve(INT64 a, INT64 b, INT64& x, INT64& y)
{
	//递归终止条件
	if (b == 0)
	{
		//gcd(1,0) == 1 此时一定满足a=1,b=0(前提是互质)
		// 要使得等式成立 直接取x=1,y=0 <===> 1 == 1
		x = 1;
		y = 0;
		return a;
	}
	//递归 新传入b,a%b,x1,y1
	INT64 x1 = 0, y1 = 0;
	INT64 gcdRes = GCD_EEA_Recurve(b, a % b, x1, y1);
	//递归结束 向前跟新x0,y0
	x = y1;
	y = x1 - a / b * y1;
	return gcdRes;
}

INT64 GCD_EEA(INT64 a, INT64 b, INT64& x, INT64& y)
{
	INT64 quotiment = 0, remainder = 0;
	//栈底层分配器用std::vector减少开销 不使用默认的deque
	std::stack<INT64, std::vector<INT64>> s;
	//用栈替代递归
	while (b != 0)
	{
		quotiment = a / b;
		remainder = a % b;
		//商入入栈 (不是余数入栈!!!!!! 之前错了)
		s.push(quotiment);
		a = b;
		b = remainder;
	}
	//终止最后一步一定是xn=1,yn=0
	INT64 xn = 1, yn = 0;
	INT64 temp_xn = 0;
	//逐个出栈
	while (!s.empty())
	{
		//逐个出栈跟新xn,yn
		temp_xn = xn;
		xn = yn;
		yn = temp_xn - s.top() * yn;
		s.pop();
	}
	//跟新最终的结果集
	x = xn, y = yn;
	return a;
}

UINT32 Quick_InverseMod(UINT32 a, UINT32 b)
{
	INT64 x = 0, y = 0;
	INT64 a_64 = static_cast<INT64>(a);
	INT64 b_64 = static_cast<INT64>(b);
	//gcd(a,b) == 1才有逆元
	if (GCD_EEA(a_64, b_64, x, y) != 1) { return 0; }
	//x为负数 需要修正到UINT32范围内的整数 先负数靠0再0修正
	if (x < 0) { x = (x % b_64 + b_64); }
	return static_cast<UINT32>(x);
}

UINT32 MulMod_Montgomery(UINT32 a, UINT32 b, UINT32 mod)
{
	if (mod == 0) throw std::invalid_argument("mod cannot be zero");
	if (mod == 1) return 0; // 任何数mod1=0
	if (mod % 2 == 0) { return static_cast<UINT64>((a % mod)) * static_cast<UINT64>(b % mod) % static_cast<UINT64>(mod); }

	//取基数R 2^n
	UINT32 R = 1U;
	//mod本身不是2次幂 取最小大于mod的2次幂
	while (R < mod) { R <<= 1; }

	//mod本身就是2次幂 不需要蒙直接通过公式法拆分移位
	if (R == mod)
	{
		R -= 1;
		// a*b%mod == ((a%mod) * (b%mod)) %mod
		return ((a & R) * (b & R)) & R;
	}
	//求逆元R_inv
	UINT32 R_inv = Quick_InverseMod(R, mod);
	//求逆元N_inv
	UINT32 N_inv = Quick_InverseMod(mod, R);
	//求N'
	UINT32 N = (-static_cast<INT64>(N_inv)) % R + R;

	//修正区域
	a = a * R % mod;	//3
	b = b * R % mod;	//2

	UINT32 t = a * b;	//6
	UINT32 m = t * N % R;
	UINT32 u = (t + m * mod) / R;

	// 蒙哥马利域转回普通域
	UINT32 result = static_cast<UINT32>((static_cast<UINT64>(u) * R_inv) % mod);
	return result;
}

// 扩展欧几里得求模逆（仅适用于gcd(a,mod)=1）
UINT32 InverseMod_Forward(UINT32 a, UINT32 mod)
{
	INT64 old_r = a, r = mod;
	INT64 old_s = 1, s = 0;
	INT64 q = 0;
	while (r != 0) {
		q = old_r / r;
		// 交换r和old_r
		INT64 temp = r; r = old_r - q * r; old_r = temp;
		// 交换s和old_s
		temp = s; s = old_s - q * s; old_s = temp;
	}
	// 保证逆元为正
	old_s = (old_s % mod + mod) % mod;
	return static_cast<UINT32>(old_s);
}

