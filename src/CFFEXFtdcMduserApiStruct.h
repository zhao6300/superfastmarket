/////////////////////////////////////////////////////////////////////////
///@system 新一代交易所系统
///@company 中国金融期货交易所股份有限公司
///@file CFFEXFtdcMdApiStruct.h
///@brief 定义了客户端接口
///@history
/////////////////////////////////////////////////////////////////////////

#if !defined(_FTDCMDSTRUCT_H)
#define _FTDCMDSTRUCT_H

#ifdef __cplusplus
extern "C" {
#endif

#if _MSC_VER > 1000
#pragma once
#endif  // _MSC_VER > 1000

#include "CFFEXFtdcMduserApiDataType.h"

#pragma pack(push, 1)  // Set alignment to 1 byte

/// 信息分发
struct CFfexFtdcMdDisseminationField {
  /// 序列系列号
  TFfexFtdcMdSequenceSeriesType SequenceSeries;
  /// 序列号
  TFfexFtdcMdSequenceNoType SequenceNo;
};

/// 响应信息
struct CFfexFtdcMdRspInfoField {
  /// 错误代码
  TFfexFtdcMdErrorIDType ErrorID;
  /// 错误信息
  TFfexFtdcMdErrorMsgType ErrorMsg;
};

/// 用户登录请求
struct CFfexFtdcMdReqUserLoginField {
  /// 交易日
  TFfexFtdcMdDateType TradingDay;
  /// 交易用户代码
  TFfexFtdcMdUserIDType UserID;
  /// 会员代码
  TFfexFtdcMdParticipantIDType ParticipantID;
  /// 密码
  TFfexFtdcMdPasswordType Password;
  /// 用户端产品信息
  TFfexFtdcMdProductInfoType UserProductInfo;
  /// 接口端产品信息
  TFfexFtdcMdProductInfoType InterfaceProductInfo;
  /// 协议信息
  TFfexFtdcMdProtocolInfoType ProtocolInfo;
  /// 数据中心代码
  TFfexFtdcMdDataCenterIDType DataCenterID;
};

/// 用户登录应答
struct CFfexFtdcMdRspUserLoginField {
  /// 交易日
  TFfexFtdcMdDateType TradingDay;
  /// 登录成功时间
  TFfexFtdcMdTimeType LoginTime;
  /// 最大本地报单号
  TFfexFtdcMdOrderLocalIDType MaxOrderLocalID;
  /// 交易用户代码
  TFfexFtdcMdUserIDType UserID;
  /// 会员代码
  TFfexFtdcMdParticipantIDType ParticipantID;
  /// 交易系统名称
  TFfexFtdcMdTradingSystemNameType TradingSystemName;
  /// 数据中心代码
  TFfexFtdcMdDataCenterIDType DataCenterID;
  /// 会员私有流当前长度
  TFfexFtdcMdSequenceNoType PrivateFlowSize;
  /// 交易员私有流当前长度
  TFfexFtdcMdSequenceNoType UserFlowSize;
};

/// 用户登出请求
struct CFfexFtdcMdReqUserLogoutField {
  /// 交易用户代码
  TFfexFtdcMdUserIDType UserID;
  /// 会员代码
  TFfexFtdcMdParticipantIDType ParticipantID;
};

/// 用户登出应答
struct CFfexFtdcMdRspUserLogoutField {
  /// 交易用户代码
  TFfexFtdcMdUserIDType UserID;
  /// 会员代码
  TFfexFtdcMdParticipantIDType ParticipantID;
};

/// 合约
struct CFfexFtdcMdInstrumentField {
  /// 结算组代码
  TFfexFtdcMdSettlementGroupIDType SettlementGroupID;
  /// 产品代码
  TFfexFtdcMdProductIDType ProductID;
  /// 产品组代码
  TFfexFtdcMdProductGroupIDType ProductGroupID;
  /// 基础商品代码
  TFfexFtdcMdInstrumentIDType UnderlyingInstrID;
  /// 产品类型
  TFfexFtdcMdProductClassType ProductClass;
  /// 持仓类型
  TFfexFtdcMdPositionTypeType PositionType;
  /// 执行价
  TFfexFtdcMdPriceType StrikePrice;
  /// 期权类型
  TFfexFtdcMdOptionsTypeType OptionsType;
  /// 合约数量乘数
  TFfexFtdcMdVolumeMultipleType VolumeMultiple;
  /// 合约基础商品乘数
  TFfexFtdcMdUnderlyingMultipleType UnderlyingMultiple;
  /// 合约代码
  TFfexFtdcMdInstrumentIDType InstrumentID;
  /// 合约名称
  TFfexFtdcMdInstrumentNameType InstrumentName;
  /// 交割年份
  TFfexFtdcMdYearType DeliveryYear;
  /// 交割月
  TFfexFtdcMdMonthType DeliveryMonth;
  /// 提前月份
  TFfexFtdcMdAdvanceMonthType AdvanceMonth;
  /// 当前是否交易
  TFfexFtdcMdBoolType IsTrading;
  /// 期权系列代码
  TFfexFtdcMdOptionSeriesIDType OptionSeriesID;
};

/// 深度市场行情
struct CFfexFtdcMdDepthMarketDataField {
  /// 交易日
  TFfexFtdcMdDateType TradingDay;
  /// 结算组代码
  TFfexFtdcMdSettlementGroupIDType SettlementGroupID;
  /// 结算编号
  TFfexFtdcMdSettlementIDType SettlementID;
  /// 最新价
  TFfexFtdcMdPriceType LastPrice;
  /// 昨结算
  TFfexFtdcMdPriceType PreSettlementPrice;
  /// 昨收盘
  TFfexFtdcMdPriceType PreClosePrice;
  /// 昨持仓量
  TFfexFtdcMdLargeVolumeType PreOpenInterest;
  /// 今开盘
  TFfexFtdcMdPriceType OpenPrice;
  /// 最高价
  TFfexFtdcMdPriceType HighestPrice;
  /// 最低价
  TFfexFtdcMdPriceType LowestPrice;
  /// 数量
  TFfexFtdcMdVolumeType Volume;
  /// 成交金额
  TFfexFtdcMdMoneyType Turnover;
  /// 持仓量
  TFfexFtdcMdLargeVolumeType OpenInterest;
  /// 今收盘
  TFfexFtdcMdPriceType ClosePrice;
  /// 今结算
  TFfexFtdcMdPriceType SettlementPrice;
  /// 涨停板价
  TFfexFtdcMdPriceType UpperLimitPrice;
  /// 跌停板价
  TFfexFtdcMdPriceType LowerLimitPrice;
  /// 昨虚实度
  TFfexFtdcMdRatioType PreDelta;
  /// 今虚实度
  TFfexFtdcMdRatioType CurrDelta;
  /// 最后修改时间
  TFfexFtdcMdTimeType UpdateTime;
  /// 最后修改毫秒
  TFfexFtdcMdMillisecType UpdateMillisec;
  /// 合约代码
  TFfexFtdcMdInstrumentIDType InstrumentID;
  /// 申买价一
  TFfexFtdcMdPriceType BidPrice1;
  /// 申买量一
  TFfexFtdcMdVolumeType BidVolume1;
  /// 申卖价一
  TFfexFtdcMdPriceType AskPrice1;
  /// 申卖量一
  TFfexFtdcMdVolumeType AskVolume1;
  /// 申买价二
  TFfexFtdcMdPriceType BidPrice2;
  /// 申买量二
  TFfexFtdcMdVolumeType BidVolume2;
  /// 申卖价二
  TFfexFtdcMdPriceType AskPrice2;
  /// 申卖量二
  TFfexFtdcMdVolumeType AskVolume2;
  /// 申买价三
  TFfexFtdcMdPriceType BidPrice3;
  /// 申买量三
  TFfexFtdcMdVolumeType BidVolume3;
  /// 申卖价三
  TFfexFtdcMdPriceType AskPrice3;
  /// 申卖量三
  TFfexFtdcMdVolumeType AskVolume3;
  /// 申买价四
  TFfexFtdcMdPriceType BidPrice4;
  /// 申买量四
  TFfexFtdcMdVolumeType BidVolume4;
  /// 申卖价四
  TFfexFtdcMdPriceType AskPrice4;
  /// 申卖量四
  TFfexFtdcMdVolumeType AskVolume4;
  /// 申买价五
  TFfexFtdcMdPriceType BidPrice5;
  /// 申买量五
  TFfexFtdcMdVolumeType BidVolume5;
  /// 申卖价五
  TFfexFtdcMdPriceType AskPrice5;
  /// 申卖量五
  TFfexFtdcMdVolumeType AskVolume5;
  /// 上带价
  TFfexFtdcMdPriceType BandingUpperPrice;
  /// 下带价
  TFfexFtdcMdPriceType BandingLowerPrice;
};

/// 公告
struct CFfexFtdcMdMarketDataBulletinField {
  /// 交易日
  TFfexFtdcMdDateType TradingDay;
  /// 公告编号
  TFfexFtdcMdBulletinIDType BulletinID;
  /// 公告类型
  TFfexFtdcMdNewsTypeType NewsType;
  /// 紧急程度
  TFfexFtdcMdNewsUrgencyType NewsUrgency;
  /// 发送时间
  TFfexFtdcMdTimeType SendTime;
  /// 消息摘要
  TFfexFtdcMdAbstractType Abstract;
  /// 消息正文
  TFfexFtdcMdContentType Content;
};

/// 合约状态
struct CFfexFtdcMdInstrumentStatusField {
  /// 结算组代码
  TFfexFtdcMdSettlementGroupIDType SettlementGroupID;
  /// 合约代码
  TFfexFtdcMdInstrumentIDType InstrumentID;
  /// 合约交易状态
  TFfexFtdcMdInstrumentStatusType InstrumentStatus;
  /// 交易阶段编号
  TFfexFtdcMdTradingSegmentSNType TradingSegmentSN;
  /// 进入本状态时间
  TFfexFtdcMdTimeType EnterTime;
  /// 进入本状态原因
  TFfexFtdcMdInstStatusEnterReasonType EnterReason;
  /// 交易时段
  TFfexFtdcMdTradePhaseIDType TradePhaseID;
};

/// 行情组播心跳
struct CFfexFtdcMdMultiHeartBeatField {
  /// 行情主题号
  TFfexFtdcMdSequenceSeriesType TopicID;
  /// 最新序号
  TFfexFtdcMdSequenceNoType LastSeqNo;
  /// 当前时间
  TFfexFtdcMdTimeType CurrTime;
  /// 组播通道地址
  TFfexFtdcMdMultiIPAddrType MultiIPAddr;
};

#ifdef __cplusplus
}
#endif

#pragma pack(pop)  // Restore previous alignment

#endif
