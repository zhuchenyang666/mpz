#include"Utils.h"
#include<iostream>
using namespace std;
UINT64 Max(const UINT64& x, const  UINT64& y)
{
	return x > y ? x : y;
}

UINT64 Min(const UINT64& x, const UINT64& y)
{
	return x < y ? x : y;
}

UINT64 BCD_UINT_U(const BYTE* bcds, int size) {
	if (!bcds) {
		return 0;
	}
	//屏蔽大小端 只从数值上转换
	int maxShift = (size - 1) * 8;
	UINT64 result = 0;
	for (int i = 0; i < size; i++) {
		result |= (UINT64)bcds[i] << (maxShift - 8 * i);
	}
	return result;
}

void UINT_BCD_U(UINT64 uNum, BYTE* dst, int decSize) {
	if (!dst) {
		return;
	}
	int maxShift = (decSize - 1) * 8;
	for (int i = 0; i < decSize; i++) {
		dst[i] = (uNum >> (maxShift - i * 8)) & 0xFF;
	}
}

void Bytes_Xor(const BYTE* A, const BYTE* B, BYTE* C, int size)
{
	if (!A || !B || !C) { return; }
	for (int i = 0; i < size; i++) { C[i] = A[i] ^ B[i]; }
}

char hex_asc_single_u(char hex)
{
	hex = hex & 0x0F;
	if (hex >= 0 && hex <= 9) {
		return hex + '0';
	}
	else if (hex >= 0x0A && hex <= 0x0F) {
		return hex - 0x0A + 'A';
	}
	else {
		return '#';
	}
}

void hexs_ascs_cu(const char* src, size_t srcSize, char* dst)
{
	if (!src || !dst) {
		return;
	}
	static const char mMap[17] = "0123456789ABCDEF";
	int index = 0;
	for (size_t i = 0; i < srcSize; i++) {
		dst[index++] = mMap[(src[i] >> 4) & 0x0f];
		dst[index++] = mMap[src[i] & 0x0f];
	}
	//末尾填充'\0'
	dst[index++] = '\0';
}

char asc_hex_single_u(char asc)
{
	asc = asc & 0x7F;
	if (asc >= '0' && asc <= '9') {
		return asc - '0';
	}
	else if (asc >= 'A' && asc <= 'F') {
		return asc - 'A' + 0x0A;
	}
	else if (asc >= 'a' && asc <= 'f') {
		return asc - 'a' + 0x0A;
	}
	//其他错误 返回'#' 即35
	else {
		return '#';
	}
}

char asc_dec_single_u(char asc)
{
	asc = asc & 0x7F;
	if (asc >= '0' && asc <= '9') {
		return asc - '0';
	}
	else {
		return '#';
	}
}

void ascs_decs_u(const char* src, size_t srcSize, char* dst) {
	if (!src || !dst) {
		return;
	}
	int dstIdx = 0;
	for (int i = 0; i < srcSize; i++) {
		dst[dstIdx++] = asc_dec_single_u(src[i]);
	}
};

void ascs_hexs_cu(const char* src, size_t srcSize, char* dst)
{
	if (!src || !dst) {
		return;
	}
	if (srcSize <= 0) {
		return;
	}
	//奇数输入 需要前面填充1个 0 其实就是填充0 索引在原来遍历基础上+1
	int pad = 0;
	if (srcSize % 2 == 1) {
		dst[0] = 0;
		pad = 1;
	}
	for (int i = 0; i < srcSize; i++) {
		char hc = asc_hex_single_u(src[i]);
		int orderIdx = pad + i;
		int dstIdx = orderIdx / 2;
		//偶数索引 存在高字节
		if (orderIdx % 2 == 0) {
			dst[dstIdx] |= (hc << 4);
		}
		//奇数索引 存在低字节
		else {
			dst[dstIdx] |= hc;
		}
	}
}

std::string toString(UINT64 uVal, int base, bool uppercase)
{
	//支持2,8,10,16进制转化 理论上其实也支持任意自定义 只要字符映射足够
	if (base != 2 && base != 8 && base != 10 && base != 16) {
		return {};
	}
	if (uVal == 0) {
		return "0";
	}
	//固定映射表
	const char* uMap = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
	//长度最大也就几十
	//先获取长度
	UINT64 un = uVal;
	int retSize = 0;
	string res;
	while (un) {
		retSize++;
		un /= base;
	}
	//预留实际长度
	res.resize(retSize);
	while (uVal) {
		//从右往前截取
		res[--retSize] = uMap[uVal % base];
		uVal /= base;
	}
	// 可选微调：避免临时字符串（原逻辑是res = "0"+res，会创建临时串）
	// // 直接在头部插入，无临时字符串
	if (base == 16 && res.size() % 2 == 1) {
		res.insert(res.begin(), '0');
	}
	return res;
}

std::string toUpper(const std::string& s)
{
	string upperRes;
	upperRes.resize(s.size());
	for (char ch : s) {
		if (ch >= 'a' && ch <= 'z') {
			upperRes.push_back(ch - 32);
		}
		else {
			upperRes.push_back(ch);
		}
	}
	return upperRes;
}

std::string toLower(const std::string& s)
{
	string lowRes;
	lowRes.resize(s.size());
	for (char ch : s)
	{
		if (ch >= 'A' && ch <= 'Z') { lowRes.push_back(ch + 32); }
		else { lowRes.push_back(ch); }
	}
	return lowRes;
}

bool CheckNumString(const std::string& numStr, int base)
{
	if (numStr.empty()) {
		return false;
	}
	switch (base) {
	case 2: {
		for (const char d : numStr) {
			if (d != '0' && d != '1') {
				return false;
			}
		}
		break;
	}
	case 8: {
		for (const char d : numStr) {
			if (!(d >= '0' && d <= '7')) {
				return false;
			}
		}
		break;
	}
	case 10: {
		for (const char d : numStr) {
			if (!(d >= '0' && d <= '9')) {
				return false;
			}
		}
		break;
	}
	case 16: {
		for (const char h : numStr) {
			if (!((h >= '0' && h <= '9') || (h >= 'A' && h <= 'F') || (h >= 'a' && h <= 'f'))) {
				return false;
			}
		}
		break;
	}
	default:
		return false;
	}
	return true;
}

BYTE GetLowBit(BYTE A, BYTE lowNum)
{
	if (lowNum > 8) {
		lowNum = 8;
	}
	//将剩余高bit位清0
	BYTE shift = 8 - lowNum;
	return ((A << shift) & 0xFF) >> shift;
}

BYTE GetHighBit(BYTE A, BYTE highNum)
{
	if (highNum > 8) {
		highNum = 8;
	}
	return A >> (8 - highNum);
}

BYTE BitJoint(BYTE hChar, int hLowNum, BYTE lChar, int lHighNum)
{
	if (hLowNum + lHighNum > 8) {
		return 0;
	}
	return (GetLowBit(hChar, hLowNum) << lHighNum) | GetHighBit(lChar, lHighNum);
}


