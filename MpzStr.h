#include"Utils.h"
#include<string>
#include<vector>
struct MpzStrDivRes
{
	std::string quotient;
	std::string remainder;
};
//快速乘法 卡拉次巴算法
std::string QuickMul(const std::string& d1, const std::string& d2, int base = 10, bool checkValue = true);
std::string QuickMul(const std::string& d1, UINT64 d2, int base = 10, bool checkValue = true);

//朴素加法
std::string SimpleAdd(const std::string& d1, const std::string& d2, int base = 10, bool checkValue = true);

//朴素加法累加
std::string SimpleSum(const std::vector<std::string>& ds, int base = 10, bool checkValue = true);

//字符串朴素除法 10进制字符串
MpzStrDivRes QuickDiv_SmallScale_Base10(const std::string& dividend, UINT32 divisor);
//字符串朴素除法 16进制字符串
MpzStrDivRes QuickDiv_SmallScale_Base16(const std::string& dividend, UINT32 divisor);
