#include"Hash.h"

static UINT32 RingShiftLeft32(UINT32 val, int n) {
	return (val << n) | ((val >> (32 - n)) & 0xFFFFFFFF);
}

int SHA1(const BYTE* src, UINT64 srcSize, BYTE* dst) {
	if (!src || !dst) {
		return 1;
	}
	//1.初始数据扩展 输出512bit,16*4B,4B为1个字,共16字 (W0,W1...W15)
	//留1bit填充固定的'1'
	UINT64 srcBitSize = (srcSize) * 8;
	//中间填充若干 '0' 满足(x+y)%512 == 448 ===>  y = (448 - x % 512) % 512 先记住公式
	UINT64 zeroPadBitSize = (448 - (srcBitSize + 1) % 512) % 512;
	//后64bit填充srcBitSize的二进制 超过64位 截取低64位
	//总大小 srcSize + padSize + 8
	UINT64 bufExSize = srcSize + (zeroPadBitSize + 1) / 8 + 8;
	BYTE* bufEx = new BYTE[bufExSize]{ 0 };
	//src
	memcpy(bufEx, src, srcSize);
	//'1'
	bufEx[srcSize] = 0x80;
	//若干'0' 初始化的时候已经填充'0' 无需再填充
	//填充长度 64bit
	UINT_BCD_U(srcBitSize, bufEx + bufExSize - 8, 8);
	//初始哈希种子
	UINT32 H0 = 0x67452301;
	UINT32 H1 = 0xEFCDAB89;
	UINT32 H2 = 0x98BADCFE;
	UINT32 H3 = 0x10325476;
	UINT32 H4 = 0xC3D2E1F0;
	//轮常量
	UINT32 K[4] = { 0x5A827999 ,0x6ED9EBA1 ,0x8F1BBCDC ,0xCA62C1D6 };
	//每512bit即64B做消息扩展,压缩函数 
	UINT64 blockCount = bufExSize / 64;
	for (UINT64 blockIdx = 0; blockIdx < blockCount; blockIdx++) {
		UINT32 a = H0;
		UINT32 b = H1;
		UINT32 c = H2;
		UINT32 d = H3;
		UINT32 e = H4;
		UINT32 f = 0;
		UINT32 T = 0;
		UINT32 Kt = 0;

		//2.位扩展输出80个32位字 (W0,W1...W79)
		UINT32 W[80] = { 0 };
		BYTE* currBlock = bufEx + blockIdx * 64;
		//W0-W15原来
		//memcpy((BYTE*)W, currBlock, 64);
		for (int i = 0; i < 16; i++) {
			W[i] = (UINT32)BCD_UINT_U(currBlock + 4 * i, 4);
		}
		//W16-W79扩展
		for (int i = 16; i < 80; i++) {
			//Wi = 循环左移 1 位 (Wi-3 XOR Wi-8 XOR Wi-14 XOR Wi-16)
			W[i] = W[i - 3] ^ W[i - 8] ^ W[i - 14] ^ W[i - 16];
			W[i] = RingShiftLeft32(W[i], 1);
		}

		//3.80轮次迭代 
		for (int t = 0; t < 80; t++) {
			//轮函数操作
			//0 ≤ t ≤ 19 f (t,b,c,d) = (b AND c) OR ((NOT b) AND d) （与或运算）
			if (t >= 0 && t <= 19) {
				f = (b & c) | (~b & d);
				Kt = K[0];
			}
			//20 ≤ t ≤ 39 f (t,b,c,d) = b XOR c XOR d 异或运算）
			else if (t >= 20 && t <= 39) {
				f = b ^ c ^ d;
				Kt = K[1];
			}
			//40 ≤ t ≤ 59 f (t,b,c,d) = (b AND c) OR (b AND d) OR (c AND d) （与或运算扩展）
			else if (t >= 40 && t <= 59) {
				f = (b & c) | (b & d) | (c & d);
				Kt = K[2];
			}
			//20 ≤ t ≤ 39 或 60 ≤ t ≤ 79 f (t,b,c,d) = b XOR c XOR d 异或运算）
			else {
				f = b ^ c ^ d;
				Kt = K[3];
			}
			//轮常量操作 T = 循环左移 5 位 (a) + f (t,b,c,d) + e + Wt + K (t)
			T = RingShiftLeft32(a, 5) + f + e + W[t] + Kt;
			//跟新a,b,c,d,e
			e = d;
			d = c;
			c = RingShiftLeft32(b, 30); //c = 循环左移 30 位 (b)
			b = a;
			a = T;
		}
		//80轮迭代结束
		//无符号数加法取有效位
		H0 += a;
		H1 += b;
		H2 += c;
		H3 += d;
		H4 += e;
	}

	//将每个 32 位的 Hi（i=0 到 4）转换为 8 位十六进制字符串（不足 8 位补前导 0）
	//拷贝到最终结果集中
	UINT_BCD_U(H0, dst, 4);
	UINT_BCD_U(H1, dst + 4, 4);
	UINT_BCD_U(H2, dst + 8, 4);
	UINT_BCD_U(H3, dst + 12, 4);
	UINT_BCD_U(H4, dst + 16, 4);

	//释放堆区
	delete[]bufEx;
	return 0;
}
