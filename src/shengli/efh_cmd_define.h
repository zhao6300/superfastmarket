/*!**********************************************************************
@node        Copyright (coffee), 2005-2022, Shengli Tech. Co., Ltd.
@file        efh_cmd_define.h
@data        2022/10/18 17:06

@brief       本接口定义数据接口结构体
************************************************************************/

#pragma once
#include <stdint.h>
#include <string.h>

#define EFH_CMD_MAX_SYMBOL_FUT      (32)                                                   //最大期货合约个数
#define EFH_CMD_MAX_SYMBOL_OPT      (128)                                                  //最大期权合约个数
#define EFH_CMD_MAX_SYMBOL          (EFH_CMD_MAX_SYMBOL_FUT + EFH_CMD_MAX_SYMBOL_OPT)      //所有合约最大个数
#define EFH_CMD_MAX_CATEGORY        (4)													   //过滤品种最大个数

#define EFH_CMD_ADDR_LEN            (20)                                                   //地址最大长度
#define EFH_CMD_FUT_SYMBOL_LEN      (8)                                                    //期货合约最大长度
#define EFH_CMD_MAX_SYMBOL_LEN      (31)                                                   //期权合约最大长度
#define EFH_SESSION_MAX             (16)                                                   //最大session配置个数
#define EFH_CMD_MAX_LEVEL           (5)                                                    //档位数

struct efh_cmd_symbol
{
    char                    m_symbol[EFH_CMD_MAX_SYMBOL_LEN];                              //合约
};

struct efh_cmd_session
{
    char                    m_ip[EFH_CMD_ADDR_LEN];                                         //ip地址
    unsigned                m_port;                                                         //端口
};

struct opt_category
{
	char					m_category[EFH_CMD_MAX_SYMBOL_LEN];								//过滤品种
};

struct efh_cmd_param
{
    efh_cmd_param()
    {
        memset(this, 0, sizeof(*this));
        m_fut_bind_cpu = -1;
        m_opt_bind_cpu = -1;
    };
    
    int                     m_num_multi_session;                                             //组播信息个数
    efh_cmd_session         m_multi_sessions[EFH_SESSION_MAX];                               //组播信息

    bool                    m_b_config_fut_symbol;                                           //是否期货配置合约
    bool                    m_b_config_opt_symbol;                                           //是否期权配置合约

    bool                    m_b_filtrate_opt;                                                //全合约模式下是否过滤期权合约
	opt_category			m_opt_category[EFH_CMD_MAX_CATEGORY];							 //全合约模式过滤模式下，期权过滤种类
	int						m_num_category;													 //品种个数

    efh_cmd_symbol          m_symbols_fut[EFH_CMD_MAX_SYMBOL_FUT];                           //配置的合约
    int                     m_num_symbol_fut;                                                //合约个数
	efh_cmd_symbol          m_symbols_opt[EFH_CMD_MAX_SYMBOL_OPT];                           //配置的合约
	int                     m_num_symbol_opt;                                                //合约个数

    int                     m_fut_bind_cpu;                                                  //期货接收绑定cpu
    int                     m_opt_bind_cpu;                                                  //期权接收绑定cpu
};

#pragma pack(push, 1)

struct efc_cmd_harf_info
{
	int m_hw_version;
	int m_sw_version;
	int m_dr_version;
	int m_temperature;
	int m_cfg_fut_symbol;
	int m_cfg_opt_symbol;
	int m_no_cfg_fut_symbol;
	int m_no_cfg_opt_symbol;
};

struct efh_cmd_price_lx
{
    double                  m_price;                                                         //价格
    int                     m_volume;                                                        //数量
};

struct efh_cmd_future
{
    char                    m_symbol[EFH_CMD_FUT_SYMBOL_LEN];                                //合约代码
    int32_t                 m_update_time;                                                   //最后修改时间
    int16_t                 m_milliseconds;                                                  //最后毫秒数
    double                  m_open_px;                                                       //今开盘价
    double                  m_high_px;                                                       //最高价
    double                  m_low_px;                                                        //最低价
    double                  m_high_limit_px;                                                 //涨停价
    double                  m_low_limit_px;                                                  //跌停价
    double                  m_last_px;                                                       //最新价
    int32_t                 m_last_share;                                                    //数量
    double                  m_turnover;                                                      //成交金额
    double                  m_open_interest;                                                 //持仓量
    efh_cmd_price_lx        m_bids[EFH_CMD_MAX_LEVEL];                                       //买5档
    efh_cmd_price_lx        m_asks[EFH_CMD_MAX_LEVEL];                                       //卖5档
	char                    m_reserved[6];                                                   //保留字段
};

struct efh_cmd_option
{
    char                    m_symbol[EFH_CMD_MAX_SYMBOL_LEN];                                //合约代码
    int32_t                 m_update_time;                                                   //最后修改时间
    int16_t                 m_milliseconds;                                                  //最后毫秒数
    double                  m_open_px;                                                       //今开盘
    double                  m_high_px;                                                       //最高价
    double                  m_low_px;                                                        //最低价
    double                  m_high_limit_px;                                                 //涨停价
    double                  m_low_limit_px;                                                  //跌停价
    double                  m_last_px;                                                       //最新价
    int32_t                 m_last_share;                                                    //数量
    double                  m_turnover;                                                      //成交金额
    double                  m_open_interest;                                                 //持仓量
    efh_cmd_price_lx        m_bids[EFH_CMD_MAX_LEVEL];                                       //买5档
    efh_cmd_price_lx        m_asks[EFH_CMD_MAX_LEVEL];                                       //卖5档
	char                    m_reserved[7];                                                   //保留字段
};

#pragma pack(pop)
