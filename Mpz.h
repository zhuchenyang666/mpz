#pragma once
#include"Utils.h"
#include<vector>
#include<ostream>
#include "MpzAllocator.h"

#ifdef MPZ_API_EXPORTS
#define MPZ_API  __declspec(dllexport)
#else
#define MPZ_API  __declspec(dllimport)
#endif // MPZ_API_EXPORTS


#define MPZ_DATA_SCALE  51200
#if MPZ_DATA_SCALE >= 51200
using BigIntBlocks = std::vector<UINT32, MpzAllocator<UINT32>>;
#else
using BigIntBlocks = std::vector<UINT32>;
#endif
class mpz_int;

//using BigIntBlocks = std::vector<UINT32>;
using SmallIntBlocks = std::vector<UINT8>;
using BigIntStr = std::string;
using BigIntDivMod = std::pair<BigIntBlocks, BigIntBlocks>;
using MpzDivMod = std::pair<mpz_int, mpz_int>;
using MpzPairKey = std::pair<mpz_int, mpz_int>;

struct MpzStrDivRes
{
	std::string quotient;
	std::string remainder;
};

//乘法中间结构体
class MPZ_API MulPair
{
public:
	BigIntBlocks X;
	BigIntBlocks Y;
	size_t Status;

	MulPair() :X({}), Y({}), Status(0) {}

	MulPair(const BigIntBlocks& x, const BigIntBlocks& y, size_t status)
		:X(x), Y(y), Status(status)
	{
	}

	MulPair(const MulPair& other)
	{
		X = other.X;
		Y = other.Y;
		Status = other.Status;
	}

	MulPair(MulPair&& other) noexcept
	{
		X = std::move(other.X);
		Y = std::move(other.Y);
		Status = other.Status;
	}

	MulPair& operator=(const MulPair& other)
	{
		X = other.X;
		Y = other.Y;
		Status = other.Status;
		return *this;
	}

	MulPair& operator=(MulPair&& other) noexcept
	{
		X = std::move(other.X);
		Y = std::move(other.Y);
		Status = other.Status;
		return *this;
	}

	~MulPair() = default;
};

//大整型类
class MPZ_API mpz_int
{
public:
	//线程模式
	enum MpzThreadMode
	{
		SingleThreadMode,	//单线程
		MulThreadMode,		//多线程
	};

	//输出规则枚举
	enum MpzOutputFormat
	{
		HexFormat,		//16进制输出
		DecFormat,		//10进制输出
		DefaultFormat	//默认16进制输出
	};

	//负数处理规则枚举
	enum MpzNegativeRule {
		GroundRule,		//地板除法 Python 更标准
		ToZeroRule,		//靠零除法 Cpp 兼容
		DefaultRule		//默认地板除法
	};

	//默认构造 无效数据
	explicit mpz_int() :_Valid(false), _Positive(1), _BigIntBlocks({ 0 }) {}

	//有符号整数特化 支持所有类型的有符号数
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>&& std::is_signed_v<Integer>, int> = 0>
	explicit mpz_int(Integer smallInteger)
	{
		if (smallInteger == 0)
		{
			_BigIntBlocks = { 0 };
			_Positive = 1;
			_Valid = true;
			return;
		}
		UINT64 value = 0;
		if (smallInteger < 0)
		{
			_Positive = -1;
			value = static_cast<UINT64>(-smallInteger);
		}
		else
		{
			_Positive = 1;
			value = static_cast<UINT64>(smallInteger);
		}
		_BigIntBlocks = splitUINT64ToBigIntBlocks(value);
		_Valid = true;
	}

	// 无符号整数特化：std::is_unsigned_v<Integer> = true
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>&& std::is_unsigned_v<Integer>, int> = 0>
	explicit mpz_int(Integer smallInteger)
	{
		if (smallInteger == 0)
		{
			_Positive = 1;
			_BigIntBlocks = { 0 };
			_Valid = true;
			return;
		}
		// 无符号类型：全程无一元负运算，避免C4146
		_BigIntBlocks = splitUINT64ToBigIntBlocks(static_cast<UINT64>(smallInteger));
		_Positive = 1;
		_Valid = true;
	}

	//std::string构造函数
	explicit mpz_int(const BigIntStr& bigIntStr, int positive = 1, int base = 16);

	//const char* 构造函数
	explicit mpz_int(const char* bigIntCStr, int positive = 1, int base = 16);

	//BigIntBlocks构造
	explicit mpz_int(const BigIntBlocks& bigInt, int positive = 1)
		:_BigIntBlocks(TrimZero_No_Replace(bigInt)), _Positive(positive), _Valid(true)
	{
	}

public:
	//拷贝构造
	mpz_int(const mpz_int& other);

	//移动构造
	mpz_int(mpz_int&& other) noexcept;
	//移动赋值
	mpz_int& operator=(mpz_int&& other) noexcept;

	//析构
	~mpz_int() {}

	bool isVaild() const
	{
		return _Valid;
	}
	bool isPositive()const
	{
		return _Positive;
	}
	bool equalZero()const
	{
		return _Valid && mpz_int::BigInt_EqualZero(_BigIntBlocks);
	}

	static bool BigInt_EqualZero(const BigIntBlocks& B) {
		for (const auto& val : B) { if (val != 0) { return false; } }
		return true;
	}
	static bool BigInt_IsEven(const BigIntBlocks& B)
	{
		if (B.empty()) { return true; }
		return (B.back() & 0x01) == 0x00;
	}

	//运算符重载
	//批量生成 =赋值运算符重载函数 支持链式赋值 返回mpz_int&
#define DEFINE_MPZ_ASSIGN_QUTOE(TYPE,PARAM_NAME)	\
	mpz_int& operator=(TYPE PARAM_NAME)		\
	{	\
		mpz_int mpz_temp(PARAM_NAME);		\
		mpz_int::swapObj(*this,mpz_temp);;	\
		return *this;						\
	}	\
	//批量生成 =赋值运算符重载函数 支持链式赋值 返回mpz_int&
	DEFINE_MPZ_ASSIGN_QUTOE(const mpz_int&, other)				//mpz_int拷贝构造赋值
		DEFINE_MPZ_ASSIGN_QUTOE(const char*, bigIntCStr)		//const char*字符串赋值
		DEFINE_MPZ_ASSIGN_QUTOE(const BigIntStr&, bigIntStr)	//std::string赋值
		DEFINE_MPZ_ASSIGN_QUTOE(const BigIntBlocks&, bigInt)	//std::vector<UINT32>赋值
#undef DEFINE_MPZ_ASSIGN_QUTOE \

		//=====================================所有两侧大整数相关放在一块==================================================
		// 批量生成比较运算符重载函数 返回bool
#define DEFINE_MPZ_COMPARE(OP,FUNC_NAME) \
    bool operator OP (const mpz_int& other) const \
	{ \
        return FUNC_NAME(*this,other); \
    } \
	// 批量生成比较运算符重载函数 返回bool
		DEFINE_MPZ_COMPARE(== , mpz_int::Equal)							//等于
		DEFINE_MPZ_COMPARE(!= , mpz_int::NotEqual)						//不等于
		DEFINE_MPZ_COMPARE(< , mpz_int::Lower)							//小于
		DEFINE_MPZ_COMPARE(<= , mpz_int::LowerOrEqual)					//小于等于
		DEFINE_MPZ_COMPARE(> , mpz_int::Greater)						//大于
		DEFINE_MPZ_COMPARE(>= , mpz_int::GreaterOrEqual)				//大于等于
		// 释放宏
#undef DEFINE_MPZ_COMPARE \

		// 批量生成算术运算 不带 =赋值的运算符重载函数 返回mpz_int
#define DEFINE_MPZ_COMPUTE_NO_QUTOE(OP,FUNC_NAME) \
    mpz_int operator OP (const mpz_int& other) const { \
        return FUNC_NAME(*this,other); \
    } \
	// 批量生成算术运算 不带 =赋值的运算符重载函数 返回mpz_int
		DEFINE_MPZ_COMPUTE_NO_QUTOE(+, mpz_int::SimpleAdd)				//加法
		DEFINE_MPZ_COMPUTE_NO_QUTOE(-, mpz_int::SimpleSub_Mendcode)		//减法
		DEFINE_MPZ_COMPUTE_NO_QUTOE(*, mpz_int::QuickMul)				//乘法
		DEFINE_MPZ_COMPUTE_NO_QUTOE(/ , mpz_int::SimpleDivOnly)			//除法
		DEFINE_MPZ_COMPUTE_NO_QUTOE(%, mpz_int::SimpleModOnly)			//求模
		DEFINE_MPZ_COMPUTE_NO_QUTOE(&, mpz_int::AND)					//与
		DEFINE_MPZ_COMPUTE_NO_QUTOE(| , mpz_int::OR)					//或
		DEFINE_MPZ_COMPUTE_NO_QUTOE(^, mpz_int::XOR)					//异或
		// 释放宏
#undef DEFINE_MIXED_COMPUTE_NO_QUOTE \

	//加法赋值
		mpz_int& operator+=(const mpz_int& other)
	{
		SimpleAdd_Inplace(*this, other);
		return *this;
	}
	//减法赋值
	mpz_int& operator-=(const mpz_int& other)
	{
		SimpleSub_Mendcode_Inplace(*this, other);
		return *this;
	}
	//乘法赋值
	mpz_int& operator*=(const mpz_int& other) {
		*this = mpz_int::QuickMul(*this, other);
		return *this;
	}
	//除法赋值
	mpz_int& operator/=(const mpz_int& other) {
		*this = mpz_int::SimpleDivOnly(*this, other);
		return *this;
	}
	//求模赋值
	mpz_int& operator%=(const mpz_int& other) {
		*this = mpz_int::SimpleModOnly(*this, other);
		return *this;
	}
	//与赋值
	mpz_int& operator&=(const mpz_int& other) {
		AND_Inplace(*this, other);
		return *this;
	}
	//或赋值
	mpz_int& operator|=(const mpz_int& other) {
		OR_Inplace(*this, other);
		return *this;
	}
	//异或赋值
	mpz_int& operator^=(const mpz_int& other) {
		XOR_Inplace(*this, other);
		return *this;
	}
	//取反~运算符
	mpz_int operator~()const
	{
		return NOT(*this);
	}
	//负号符号位取反
	mpz_int operator-()const
	{
		//原来错误的
		//_Positive *= -1;
		//return *this;
		//修改后
		mpz_int res(*this);
		res._Positive *= -1;
		return res;
	}
	//正号不做任何改变
	mpz_int operator+()
	{
		return *this;
	}
	//后置++ --  返回值
	mpz_int operator++(int)
	{
		mpz_int old_val(*this);
		SimpleAdd_Inplace(*this, mpz_int::MPZ_ONE);
		return old_val;
	}
	mpz_int operator--(int)
	{
		mpz_int old_val(*this);
		SimpleSub_Mendcode_Inplace(*this, mpz_int::MPZ_ONE);
		return old_val;
	}
	//++--前置 返回引用
	mpz_int& operator++()
	{
		SimpleAdd_Inplace(*this, MPZ_ONE);
		return *this;
	}
	mpz_int& operator--()
	{
		SimpleSub_Mendcode_Inplace(*this, MPZ_ONE);
		return *this;
	}
	//=====================================所有混合整数 放在一块==================================================
	//赋值
	//std::is_integral_v 是编译期 “过滤器”，只让整型匹配模板，这是避免冲突的核心。
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0>
	mpz_int& operator=(Integer smallInteger)
	{
		//会调用整数模版构造函数 不用再去手动处理不同的整数类型
		mpz_int mpz_temp(smallInteger);
		mpz_int::swapObj(*this, mpz_temp);
		return *this;
	}

	//生成批量比较运算符重载函数 返回bool  转化成mpz_int比较 效率差不太多
#define DEFINE_MIXED_COMPARE(OP,FUNC_NAME)\
	/* mpz_int OP Integer */	\
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0>\
		bool operator OP(Integer smallInteger)const \
	{\
		return FUNC_NAME(*this, mpz_int(smallInteger)); \
	}\
	/* Integer OP mpz_int */ \
		template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0>\
		friend bool operator OP(Integer smallInteger, const mpz_int& mpz) \
	{\
		return FUNC_NAME(mpz_int(smallInteger),mpz); \
	}\
		//生成批量比较运算符重载函数 返回bool
	DEFINE_MIXED_COMPARE(== , mpz_int::Equal)				//等于
		DEFINE_MIXED_COMPARE(!= , mpz_int::NotEqual)		//不等于
		DEFINE_MIXED_COMPARE(< , mpz_int::Lower)			//小于
		DEFINE_MIXED_COMPARE(<= , mpz_int::LowerOrEqual)	//小于等于
		DEFINE_MIXED_COMPARE(> , mpz_int::Greater)			//大于
		DEFINE_MIXED_COMPARE(>= , mpz_int::GreaterOrEqual)	//大于等于
		// 释放宏
#undef DEFINE_MIXED_COMPARE \

	//移位先不考虑诡异的移位位数 通常移位数量在UINT32范围之内
		mpz_int operator<<(UINT32 shift)const;
	mpz_int operator>>(UINT32 shift)const;
	mpz_int& operator<<=(UINT32 shift);
	mpz_int& operator>>=(UINT32 shift);
	//算术运算 不带 =赋值的运算符 返回mpz_int 先转两个mpz_int 后续实际优化中可能用更快的算法 
#define DEFINE_MIXED_COMPUTE_NO_QUOTE(OP) \
    /* 1. mpz_int OP Integer - 模板 */ \
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0> \
    mpz_int operator OP (Integer smallInteger) const \
	{ \
        return *this OP mpz_int(smallInteger); \
    } \
    /* 2. Integer op mpz_int - 友元模版 */ \
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0> \
    friend mpz_int operator OP (Integer smallInteger, const mpz_int& mpz) \
	{ \
        return mpz_int(smallInteger) OP mpz; \
    } \
	// 批量生成 大小整数算术运算符重载函数 返回mpz_int
	DEFINE_MIXED_COMPUTE_NO_QUOTE(+)		//加法
		DEFINE_MIXED_COMPUTE_NO_QUOTE(-)	//减法
		DEFINE_MIXED_COMPUTE_NO_QUOTE(*)	//乘法
		DEFINE_MIXED_COMPUTE_NO_QUOTE(/ )	//除法
		DEFINE_MIXED_COMPUTE_NO_QUOTE(%)	//求模
		DEFINE_MIXED_COMPUTE_NO_QUOTE(&)	//与
		DEFINE_MIXED_COMPUTE_NO_QUOTE(| )	//或
		DEFINE_MIXED_COMPUTE_NO_QUOTE(^)	//异或
		// 释放宏
#undef DEFINE_MIXED_COMPUTE_NO_QUOTE \


	//格式、输出、工具相关
	//自定义数据规模处理
		static void SetSingleThreadMode()
	{
		mpz_int::ThreadMode = mpz_int::SingleThreadMode;
	}
	static void SetMulThreadMode();

	//自定义设置输出格式
	static void SetHexOutputFormat()
	{
		mpz_int::OutputFormat = mpz_int::HexFormat;
	}
	static void SetDecOutputFormat()
	{
		mpz_int::OutputFormat = mpz_int::DecFormat;
	}
	static MpzOutputFormat GetOutputFormat() {
		return mpz_int::OutputFormat;
	}

	//自定义负数求商求余处理规则
	static void SetGroundNegativeRule()
	{
		mpz_int::NegativeRule = mpz_int::GroundRule;
	}
	static void SetToZeroNegativeRule()
	{
		mpz_int::NegativeRule = mpz_int::ToZeroRule;
	}
	static MpzNegativeRule GetNegativeRule()
	{
		return mpz_int::NegativeRule;
	}

	static void SetMulThreadThreshold(size_t blockSize)
	{
		//最少1024块 否则不开启多线程 ===>1024块UINT32 可能多线程才有优势 在12400cpu上 越往后速度提升越明显
		if (blockSize >= 1024) { mpz_int::ThreadThreshold = blockSize; }
	}

	static BigIntStr DecToHex_Str(const BigIntStr& bigIntStr);
	static BigIntStr HexToDec_Str(const BigIntStr& bigIntStr);

	//格式化10进制输出结果
	BigIntStr Dec()const;
	//格式化16进制输出结果
	BigIntStr Hex()const;
	//格式化输出 默认16进制输出
	//必须添加friend关键字 否则ostream访问不了类的私有内容
	friend std::ostream& operator<<(std::ostream& sout, const mpz_int& mpz);

	//算术运算 带 =赋值的运算符 返回mpz_int& 先转两个mpz_int 后续实际优化中可能用更快的算法 
#define DEFINE_MIXED_COMPUTE_QUOTE(OP) \
    /* mpz_int OP Integer  */ \
	template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>, int> = 0> \
    mpz_int& operator OP (Integer smallInteger){ \
        return *this OP mpz_int(smallInteger); \
    } \

	//批量生成 大小整数算术运算符重载函数 返回mpz_int&
	DEFINE_MIXED_COMPUTE_QUOTE(+= )			//加法赋值
		DEFINE_MIXED_COMPUTE_QUOTE(-= )		//减法赋值
		DEFINE_MIXED_COMPUTE_QUOTE(*= )		//乘法赋值
		DEFINE_MIXED_COMPUTE_QUOTE(/= )		//除法赋值
		DEFINE_MIXED_COMPUTE_QUOTE(%= )		//求模赋值
		DEFINE_MIXED_COMPUTE_QUOTE(&= )		//与赋值
		DEFINE_MIXED_COMPUTE_QUOTE(|= )		//或赋值
		DEFINE_MIXED_COMPUTE_QUOTE(^= )		//异或赋值
		// 释放宏 
#undef DEFINE_MIXED_COMPUTE_QUOTE

		static const mpz_int MPZ_ONE;			// 类内静态常量1
	static const mpz_int MPZ_ZERO;			//静态常量0
	static const mpz_int MPZ_INVALID;		// 类内静态无效常量
	//private:

private:

	BigIntBlocks _BigIntBlocks;				//真实存储的数据 完全封装不对外暴
	bool _Valid;							//有效数据标记
	int _Positive;							//符号标记 1正或零 -1负 

public:
	static MpzOutputFormat OutputFormat;	//输出格式 默认16进制
	static MpzNegativeRule NegativeRule;	//负数求商求余处理规则
	static MpzThreadMode ThreadMode;		//线程规模
	static size_t ThreadThreshold;			//多线程阈值
	static void swapObj(mpz_int& mpz1, mpz_int& mpz2) noexcept {
		std::swap(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
		std::swap(mpz1._Valid, mpz2._Valid);
		std::swap(mpz1._Positive, mpz2._Positive);
	}

	static BigIntStr TrimZero_No_Replace(const BigIntStr& bigIntStr, int base = 16);
	static void TrimZero_Inplace(BigIntStr& bigIntStr, int base = 16);
	static BigIntBlocks TrimZero_No_Replace(const BigIntBlocks& bigInt);
	inline static void TrimZero_Inplace(BigIntBlocks& bigInt)
	{
		BigIntBlocks::const_iterator first_of_nozero = bigInt.begin();
		while (first_of_nozero != bigInt.end() && *first_of_nozero == 0) { first_of_nozero++; }
		// 至少保留1位
		if (first_of_nozero == bigInt.end()) { bigInt = { 0 }; }
		else { bigInt.erase(bigInt.begin(), first_of_nozero); }
	}

	//非原地朴素加法
	static mpz_int SimpleAdd(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoSimpleAdd_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//原地朴素加法
	static void SimpleAdd_Inplace(mpz_int& mpz1, const mpz_int& mpz2);
	static void DoSimpleAdd_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);
	//非原地SIMD加法
	static mpz_int QuicknessAdd_SIMD(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoQuicknessAdd_Unsigned_SIMD(const BigIntBlocks& A, const BigIntBlocks& B);

	//大整数求和(主要是为了提升朴素乘法的效率 效率可以碾压卡拉巴次递归乘法在MB数据规模以下)
	static mpz_int SimpleSum(const std::vector<mpz_int>& mpzs);
	static BigIntBlocks DoSimpleSum_Unsigned(const std::vector<BigIntBlocks>& Bs);
	static BigIntBlocks DoQuicknessSum_Unsigned_MulThread(const std::vector<BigIntBlocks>& Bs);

	//补码减法适合有符号数和无符号数 本质是转化为加法
	static mpz_int SimpleSub_Mendcode(const mpz_int& mpz1, const mpz_int& mpz2);
	//借位不适合做有符号数减法有点复杂 适合无符号数原地减法
	//static mpz_int SimpleSub_Borrow(const mpz_int& mpz1, const mpz_int& mpz2);
	//非原地补码减法
	static BigIntBlocks DoSimpleSub_Unsigned_Mendcode(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//原地补码减法
	static void SimpleSub_Mendcode_Inplace(mpz_int& mpz1, const mpz_int& mpz2);
	//原地补码减法
	static void DoSimpleSub_Unsigned_Mendcode_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);
	//原地借位加法
	static void DoSimpleSub_Unsigned_Borrow_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);

	//乘除法没法真正意义上的原地 因为要多次重复利用原始的输入数据
	static mpz_int SimpleMul(const mpz_int& mpz1, const mpz_int& mpz2);
	//DoSimpleMul_Unsigned 配合 DoQuicknessSum_Unsigned_MulThread
	static BigIntBlocks DoSimpleMul_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	static mpz_int QuickMul(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoQuickMul_Unsigned_Recursion(const BigIntBlocks& B1, const BigIntBlocks& B2);
	static BigIntBlocks DoQuickMul_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int SimpleDivOnly(const mpz_int& mpz1, const mpz_int& mpz2);
	static mpz_int SimpleDivOnly_Py(const mpz_int& mpz1, const mpz_int& mpz2);
	static mpz_int SimpleDivOnly_Cpp(const mpz_int& mpz1, const mpz_int& mpz2);
	//二分除法 效率极低
	static BigIntDivMod DoSimpleDivMod_Unsigned_BinaryMethod(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//十进制试商除法 效率略高 不过也很低 仅仅适用于两数很小 且长度差为1块
	static BigIntDivMod DoSimpleDivMod_Unsigned_Dec_Trial(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//二进制试商除法 效率再高
	static BigIntDivMod DoSimpleDivMod_Unsigned_Bin_Trial(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//蒙哥马利约分除法 效率再高
	static BigIntDivMod DoSimpleDivMod_Unsigned_Montgomery(const BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int SimpleModOnly(const mpz_int& mpz1, const mpz_int& mpz2);
	static mpz_int SimpleModOnly_Py(const mpz_int& mpz1, const mpz_int& mpz2);
	static mpz_int SimpleModOnly_Cpp(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoSimpleMod_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int QuickPowMod(const mpz_int& base, const mpz_int& exp, const mpz_int& mod);
	static mpz_int QuickMulMod_Montgomery(const mpz_int& a, const mpz_int& b, const mpz_int& mod);
	//求幂模
	static BigIntBlocks DoQuickPowMod_Unsigned(const BigIntBlocks& base, const BigIntBlocks& exp, const BigIntBlocks& mod);
	static BigIntBlocks DoQuickPowMod_Unsigned_EnsureCoprime(const BigIntBlocks& base, const BigIntBlocks& exp, const BigIntBlocks& mod);
	//乘模 蒙哥马利域
	static BigIntBlocks DoQuickMulMod_Unsigned_Montgomery(const BigIntBlocks& a, const BigIntBlocks& b, const BigIntBlocks& mod);

	//有符号数
	//质数判断
	bool Is_Prime() const;
	//互质
	static bool Is_Coprime(const mpz_int& mpz1, const mpz_int& mpz2);
	//求最大公约数 普通欧几里得算法EA gcd只取正 不取负
	static mpz_int QuickGCD_EA(const mpz_int& mpz1, const mpz_int& mpz2);
	//逆元 求最大公约数 gcd(a,b) 扩展欧几里得算法EEA(这里只能用有符号数求) 同时间接求逆元
	static mpz_int QuickGCD_EEA(const mpz_int& a, const mpz_int& b, mpz_int& x);
	//求逆元
	static mpz_int QuickInverseMod(const mpz_int& a, const mpz_int& b);
	//无符号数
	//互质
	static bool DoIs_Coprime_Unsigned(const BigIntBlocks& a, const BigIntBlocks& b);
	//求最大公约数 gcd(a,b) 普通欧几里得算法EA
	static BigIntBlocks DoQuickGCD_Unsigned_EA(const BigIntBlocks& a, const BigIntBlocks& b);

	//无符号数比较 绝对值比较
	static int DoCompare_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	//有符号数比较
	static bool Lower(const mpz_int& mpz1, const mpz_int& mpz2);
	static bool LowerOrEqual(const mpz_int& mpz1, const mpz_int& mpz2);
	static bool Greater(const mpz_int& mpz1, const mpz_int& mpz2);
	static bool GreaterOrEqual(const mpz_int& mpz1, const mpz_int& mpz2);
	static bool Equal(const mpz_int& mpz1, const mpz_int& mpz2);
	static bool NotEqual(const mpz_int& mpz1, const mpz_int& mpz2);

	//有符号数，需要用补码修正模拟计算机底层 ADN OR XOR ~
	//与 或 异或 取反
	static mpz_int AND(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoAND_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	static void AND_Inplace(mpz_int& mpz1, const mpz_int& mpz2);
	static void DoAND_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int OR(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoOR_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	static void OR_Inplace(mpz_int& mpz1, const mpz_int& mpz2);
	static void DoOR_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int XOR(const mpz_int& mpz1, const mpz_int& mpz2);
	static BigIntBlocks DoXOR_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2);
	static void XOR_Inplace(mpz_int& mpz1, const mpz_int& mpz2);
	static void DoXOR_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2);

	static mpz_int NOT(const mpz_int& mpz)
	{
		if (!mpz._Valid) { return MPZ_INVALID; }
		//公式法
		//正数x → ~x = -(x+1) 负数 x → ~x = (-x)-1
		return -mpz_int(mpz + 1);
	}
	static BigIntBlocks DoNOT_Unsigned(const BigIntBlocks& B);

	static void MpzAlign_Inplace(mpz_int& mpz1, mpz_int& mpz2);
	static void BigIntAlign_Inplace(BigIntBlocks& B1, BigIntBlocks& B2);

	//先不考虑诡异的移位位数 通过在小整数范围内
	static BigIntBlocks DoLeftShift_Unsigned(const BigIntBlocks& B, UINT32 shift);
	static void DoLeftShift_Unsigned_Inplace(BigIntBlocks& B, UINT32 shift);
	static BigIntBlocks DoRightShift_Unsigned(const BigIntBlocks& B, UINT32 shift);
	static void DoRightShift_Unsigned_Inplace(BigIntBlocks& B, UINT32 shift);

	//求补码
	static mpz_int QuickTwo_Complement(const mpz_int& mpz);
	//非原地补码
	static BigIntBlocks DoQuickTwo_Complement(const BigIntBlocks& B);
	//原地补码
	static void DoQuickTwo_Complement_Inplace(BigIntBlocks& B);

	//拆分UINT64为BigIntBlocks
	static BigIntBlocks splitUINT64ToBigIntBlocks(UINT64 z)
	{
		UINT32 highVal = static_cast<UINT32>(z >> 32);
		UINT32 lowVal = static_cast<UINT32>(z);
		if (highVal == 0) { return { lowVal }; }
		else { return { highVal,lowVal }; }
	}

	//获取固定块数目
	static BigIntBlocks GetHighBlocks(const BigIntBlocks& B, size_t _Count);
	static BigIntBlocks GetLowBlocks(const BigIntBlocks& B, size_t _Count);

	//米勒-罗宾 素数测试
	static bool DoIsPrime_Unsigned(const BigIntBlocks& B);
	//生成互质配对大整数（即RSA公私钥）
	static MpzPairKey GenPairKey_Coprime(UINT32 lModeBit);
	static void GenPairKey_Coprime(UINT32 lModeBit, mpz_int& PubKey, mpz_int& PriKey);

	//硬件加速求和
	// ===================== SIMD优化的单批次加法 =====================
	// 基础无进位块加法（AVX2/SSE2优化）
	static void AddNoCarry_AVX2(const UINT32* A, const UINT32* B, UINT32* _Dst, size_t _Count);

	static void DoLeftShift_Unsigned_SIMD_Inplace(BigIntBlocks& B, size_t shift);

	static void DoRightShift_Unsigned_SIMD_Inplace(BigIntBlocks& B, size_t shift);

	//输入与输出进制完全对应 10进制
	static MpzStrDivRes QuickDiv_SmallScale_Base10(const std::string& dividend, UINT32 divisor);

	//输入与输出进制完全对应 16进制
	static MpzStrDivRes QuickDiv_SmallScale_Base16(const std::string& dividend, UINT32 divisor);
};

