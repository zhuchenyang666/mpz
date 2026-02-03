#include"MpzStr.h"
#include<iostream>
using namespace std;

static void QuickMulAlign(std::string& d1, std::string& d2)
{

	if (d1.size() > d2.size()) { d2.insert(d2.begin(), d1.size() > d2.size(), '0'); }
	else if (d1.size() < d2.size()) { d1.insert(d1.begin(), d2.size() > d1.size(), '0'); }
	//相等不做处理
}

static std::string TrimZero_No_Replace(const std::string& numStr, int base)
{
	std::string res;
	//找到开始有效位置索引
	size_t first_of_nozero = numStr.find_first_not_of('0');
	// 全'0'字符串返回"0"，而不是空字符串""
	res = first_of_nozero == std::string::npos ? "0" : numStr.substr(first_of_nozero);
	//16进制字符串压缩对齐
	if (base == 16 && res.size() % 2 == 1) {
		res.insert(res.begin(), 1, '0');
	}
	return res;
}

static std::string DoQuickMul(std::string& d1, std::string& d2, int base)
{
	//让两个数据对齐  方便快速乘法操作
	QuickMulAlign(d1, d2);

	size_t dSize = d1.size();
	//长度低于等于4 转朴素乘法 减少递归开销
	if (dSize <= 4) {
		return toString(stoull(d1, NULL, base) * stoull(d2, NULL, base), base);
	}
	size_t leftSize = dSize / 2;
	//拆分的左边的权重 要向上取整!!!!!! 很容易出错
	size_t leftWeight = dSize - leftSize;

	//长度大于4 进行递归
	//拆分成a,b,c,d 四个部分
	//拆分规则 左侧<=右侧长度 即多余长度放在右侧
	//所有中间数据必须要对齐 不然计算结果易出问题
	string a = d1.substr(0, leftSize);
	string b = d1.substr(leftSize);
	string c = d2.substr(0, leftSize);
	string d = d2.substr(leftSize);
	//分别计算ac*10^2n ,(ad+bc)*10^n, bd的结果
	string ac = DoQuickMul(a, c, base);
	string ad = DoQuickMul(a, d, base);
	string bc = DoQuickMul(b, c, base);
	string bd = DoQuickMul(b, d, base);

	string rLeft, rMid;
	rLeft = ac + string(leftWeight * 2, '0');
	//传递checkValue=false 避免重复检查 因为入口QuickMul已经检查过了
	rMid = SimpleAdd(ad, bc, base, false) + string(leftWeight, '0');
	//将所有结果加起来
	return SimpleSum({ rLeft,rMid,bd }, base, false);
}

std::string QuickMul(const std::string& d1, const std::string& d2, int base, bool checkValue)
{
	//消除无效前置数据
	string fD1 = TrimZero_No_Replace(d1, base);
	string fD2 = TrimZero_No_Replace(d2, base);

	if (checkValue) {
		//检查数据合法性 全程只检查一次
		if (!CheckNumString(fD1, base)) {
			throw std::logic_error("QuickMul invalid input:" + fD1);
		}
		if (!CheckNumString(fD2, base)) {
			throw std::logic_error("QuickMul invalid input:" + fD2);
		}
	}

	//其中1个为空 直接返回0
	if (fD1.empty() || fD2.empty()) {
		return "0";
	}
	//执行快速乘法 上面已经检查过了 避免重复检查
	return DoQuickMul(fD1, fD2, base);
}

std::string QuickMul(const std::string& d1, UINT64 d2, int base, bool checkValue)
{
	return QuickMul(d1, toString(d2, base), base, checkValue);
}

std::string SimpleAdd(const std::string& d1, const std::string& d2, int base, bool checkValue)
{
	//清空前置无效'0' 减少运算
	string fD1 = TrimZero_No_Replace(d1, base);
	string fD2 = TrimZero_No_Replace(d2, base);

	//检查数据合法性 全程只检查一次
	if (checkValue) {
		if (!CheckNumString(fD1, base)) {
			throw std::logic_error("SimpleAdd invalid input:" + fD1);
		}
		if (!CheckNumString(fD2, base)) {
			throw std::logic_error("SimpleAdd invalid input:" + fD2);
		}
	}

	//其中一个为空 直接返回另一个 无需运算
	if (fD1.empty()) {
		return fD2;
	}
	if (fD2.empty()) {
		return fD1;
	}

	//预留一位进位
	size_t maxSize = Max(fD1.size(), fD2.size());
	string result(maxSize + 1, '0');
	INT64 retIdx = maxSize;
	INT64 d1Idx = fD1.size() - 1;
	INT64 d2Idx = fD2.size() - 1;
	//进位符号
	char carry = 0;
	char c1 = 0, c2 = 0, tempSum = 0, res = 0;
	while (d1Idx >= 0 || d2Idx >= 0 || carry) {
		if (base == 16) {
			c1 = d1Idx >= 0 ? asc_hex_single_u(fD1[d1Idx--]) : 0;
			c2 = d2Idx >= 0 ? asc_hex_single_u(fD2[d2Idx--]) : 0;
		}
		else {
			c1 = d1Idx >= 0 ? asc_dec_single_u(fD1[d1Idx--]) : 0;
			c2 = d2Idx >= 0 ? asc_dec_single_u(fD2[d2Idx--]) : 0;
		}
		//没有经过检查可能有非法字符 但经过检查一定无误
		tempSum = c1 + c2 + carry;
		//跟新当前位
		res = tempSum % base;
		//跟新进位
		carry = tempSum / base;
		//易错点 hex_asc_u的转换尤其是16进制
		if (base == 16) {
			result[retIdx--] = hex_asc_single_u(res);
		}
		else {
			result[retIdx--] = (res >= '0' && res <= '9') ? res - '0' : '#';
		}
	}
	//去掉前面的所有'0' 包括没有进位空位的情况
	return TrimZero_No_Replace(result, base);
}

std::string SimpleSum(const std::vector<std::string>& ds, int base, bool checkValue)
{
	size_t sSize = ds.size();
	if (sSize == 0) {
		return "0";
	}
	if (sSize == 1) {
		return ds[0];
	}
	//构造初始数据 ds[0] 减少一次加法
	string res = ds[0];
	for (size_t i = 1; i < sSize; i++) { res = SimpleAdd(res, ds[i], base, checkValue); }
	return res;
}

//输入与输出进制完全对应 10进制
MpzStrDivRes QuickDiv_SmallScale_Base10(const std::string& dividend, UINT32 divisor)
{
	//这个方法应该是有很多溢出问题 只作为思想联系 实际不太会考虑这个办法
	//但是这个方法求摸 很快
	//除数不能是0
	if (divisor == 0) {
		throw std::logic_error("Invalid divisor 0!");
	}
	if (divisor == UINT32_MAX) {
		throw std::runtime_error("Out of calculate capacity!");
	}

	//清空前侧多余的0 至少会保留1个'0'
	string fDividend = TrimZero_No_Replace(dividend, 10);

	//这里面不要求长度 只检查内容
	if (!CheckNumString(fDividend, 10)) {
		throw std::logic_error("Invalid input " + dividend);
	}

	//只剩下'0' 除以任何数 结果都是0
	if (fDividend[0] == '0') {
		return { "0","0" };
	}

	//构造商余结构体
	MpzStrDivRes finalRes;
	//最终的商
	string quotientRes;

	//中间处理结果 小整数
	UINT64 remainderProc = 0, quotientProc = 0;
	//value 每一次参与运算的值
	UINT64 value = 0;
	//分开写 代码量稍大点 但逻辑清晰点 万一错误也方便修改
	//16进制压缩 每两个字节遍历 或者直接转化为字节串数组操作 上面已经检查过合法性
	//涉及到计算全部用无符号数 否则会出问题 不涉及四则运算没有区别
	//10进制非压缩 逐个遍历
	for (char decNumChar : fDividend) {
		//前一位余数*权重 + 当前位数值
		value = asc_dec_single_u(decNumChar) + 10 * remainderProc;
		//传递余数 给下一位
		remainderProc = value % divisor;
		//跟新商
		quotientProc = value / divisor;
		//不是div!=0才追加，而是quotient非空 或 div!=0时追加（避免丢失前导0后的有效位）
		//通俗来讲就是商的高位在出现'1'之后 后面所有的'0'都需要拼接
		//当商的高位是'0' 拼接后面的'0'没有意义
		//即找到第一个商'1' 后面即自然都添加 否则会丢失后面所有的有效'0'
		if (quotientRes.empty() && quotientProc == 0) {
			continue;
		}
		//这里的商的每一位权重不会超过10
		quotientRes.push_back(hex_asc_single_u(static_cast<BYTE>(quotientProc)));
	}

	//跟新最终的结果
	// 处理商为空的情况 div全程为0
	finalRes.quotient = quotientRes.empty() ? "0" : quotientRes;
	finalRes.remainder = toString(remainderProc, 10);
	return finalRes;
}

//输入与输出进制完全对应 16进制
MpzStrDivRes QuickDiv_SmallScale_Base16(const std::string& dividend, UINT32 divisor)
{
	//这个方法应该是有很多溢出问题 作为算法思想练习
	//但是这个方法求摸 很快
	//除数不能是0
	if (divisor == 0) {
		throw std::logic_error("Invalid divisor 0!");
	}
	if (divisor == UINT32_MAX) {
		throw std::runtime_error("Out of calculate capacity!");
	}
	//清空前侧多余的'0' 至少会保留"00"
	string fDividend = TrimZero_No_Replace(dividend, 16);

	//这里面不要求长度 只检查内容
	if (!CheckNumString(fDividend, 16)) {
		throw std::logic_error("Invalid input " + dividend);
	}

	//只剩下'0' 除以任何数 结果都是0
	if (fDividend == "00") {
		return { "00","00" };
	}

	//手动构造偶数对齐 便于后面的压缩处理 因为不影响结果
	if (fDividend.size() % 2 == 1) {
		fDividend = '0' + fDividend;
	}

	//构造商余结构体
	MpzStrDivRes finalRes;
	//中间处理结果
	string quotientRes;
	UINT64 mod = 0, divMid = 0;
	//value 每一次参与运算的值
	UINT64 value = 0;
	//分开写 代码量稍大点 但逻辑清晰点 万一错误也方便修改
	//16进制压缩 每两个字节遍历 或者直接转化为字节串数组操作 上面已经检查过合法性
	//涉及到计算全部用无符号数 否则会出问题 不涉及四则运算没有区别
	size_t orderSize = fDividend.size() / 2;
	BYTE* orderHexs = new BYTE[orderSize + 1]{ 0 };
	ascs_hexs_cu(fDividend.c_str(), fDividend.size(), (char*)orderHexs);

	for (size_t orderIdx = 0; orderIdx < orderSize; orderIdx++) {
		//前一位余数*权重 + 当前位数值
		value = orderHexs[orderIdx] + 256 * mod;
		//传递余数 给下一位
		mod = value % divisor;
		//跟新商
		divMid = value / divisor;
		if (quotientRes.empty() && divMid == 0) {
			continue;
		}
		//这里的商的每一位权重不会超过16 两位不会超过FF 放心压缩
		//!!!这里这里要进行扩展转换 比如21即0x15 要变成"15" 否则就是错的！！！
		//hex_asc_single_u因为这个函数是非压缩转化
		BYTE highByte = static_cast<BYTE>(divMid) >> 4; //保留高4位
		BYTE lowByte = static_cast<BYTE>(divMid) & 0x0F; //保留低4位

		quotientRes.push_back(hex_asc_single_u(highByte));
		quotientRes.push_back(hex_asc_single_u(lowByte));
	}

	//跟新最终的结果
	//处理商为空的情况 div全程为0
	finalRes.quotient = quotientRes.empty() ? "00" : quotientRes;
	finalRes.remainder = toString(mod, 16); //toString会自动对齐2倍数的'0'

	//释放堆区
	delete[] orderHexs;

	return finalRes;
}
