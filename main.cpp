#include"AlgMaths.h"
#include "MpzAllocator.h"
#include<iostream>
#include<iomanip>
#include<stack>
#include"Mpz.h"
using namespace std;

void test_mpz_Maths()
{
	mpz_int a("552233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCD112233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCCDD112233445566778899AABBCD");
	mpz_int b("AABBCCDD11223344556677889900");
	mpz_int mod("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141");
	//快速 乘模 运算
	//方法1 暴力法
	//cout << (a * b % mod) << endl;
	//方法2  Montgomery算法
	//cout << mpz_int::QuickMulMod_Montgomery(a, b, mod) << endl;
	//a = 0x1234, b = 0xABCD, mod = 0x1111;

	//快速 幂模 运算
	//方法1 暴力法 这个算不出来 ，中间幂次结果太大 一方面效率低 ，另一方面存储不了超大数据
	//cout << mpz_int::QuickPowMod(a, b, mod) << endl;

	//最大公因数gcd 欧几里得算法
	//cout << mpz_int::QuickGCD_EA(a, b) << endl;
	//a,b是否互质 即 gcd(a,b) == 1
	//cout << mpz_int::Is_Coprime(a, b) << endl;
	//判断一个数是质数
	//cout << b.Is_Prime() << endl;
	//cout << mod.Is_Prime() << endl;

	//求两个数的最大公因数 或者 判断是否互质 
	//cout << mpz_int::QuickGCD_EA(a, mod) << endl;
	//cout << mpz_int::Is_Coprime(a, mod) << endl;

	//求模逆
	mpz_int a_inv = mpz_int::QuickInverseMod(a, mod);
	cout << mpz_int::QuickInverseMod(a, mod) << endl;
	//验证 模逆结果  a * a_inv % mod == 1
	cout << ((a * a_inv % mod) == 1) << endl;
}

void test_Gen_PairKey()
{

	mpz_int PubKey, PriKey;
	mpz_int::GenPairKey_Coprime(2048, PubKey, PriKey);
	cout << PubKey << endl;
	cout << PriKey << endl;
}

int main() {
	//test_3DES();
	//test_hex_asc_u();
	//test_Hash();
	//test_Base64();
	//test_QuickMod();
	//test_SimpleAdd();
	return 0;
}