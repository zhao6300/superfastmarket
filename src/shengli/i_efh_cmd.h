/*!**********************************************************************
@node        Copyright (coffee), 2005-2022, Shengli Tech. Co., Ltd.
@file        efh_cmd_define.h
@data        2022/10/18 17:06

@brief       本接口定义cmd本地版 api接口
************************************************************************/
#pragma once

#include "efh_cmd_define.h"

class i_efh_cmd_event
{
public:
    virtual ~i_efh_cmd_event() {}

public:
    /*
    @上报期货数据
    @param fut 期货快照数据
    */
    virtual void on_efh_recv_fut(const efh_cmd_future &fut) = 0;

    /*
    @上报期权数据
    @param opt 期权快照数据
    */
    virtual void on_efh_recv_opt(const efh_cmd_option &opt) = 0;

public:
    /*
    @info日志上报
    @param str_info 日志信息字符串
    */
    virtual void on_efh_log_info(const char *str_info) = 0;

    /*
    @debug日志上报
    @param str_debug 日志信息字符串
    */
    virtual void on_efh_log_debug(const char *str_debug) = 0;

    /*
    @error日志上报
    @param str_error 日志信息字符串
    */
    virtual void on_efh_log_error(const char *str_error) = 0;
};

class i_efh_cmd
{
public:
    virtual ~i_efh_cmd() {}

public:

    /*
    @创建接口
    */
    static i_efh_cmd *create_efh_cmd();

    /*
    @error销毁接口
    @param p_efh 通过create_efh_cmd 创建出来的接口指针
    */
    static void destory_efh_cmd(i_efh_cmd *p_efh);

public:
    /*
    @初始化接口
    @param param 初始化接收需要参数
    @param m_event 快照以及日志回调事件接口
    */
    virtual bool init_efh_cmd(efh_cmd_param &param, i_efh_cmd_event *m_event) = 0;

    /*
    @关闭接口
    */
    virtual bool close_efh_cmd() = 0;
    
    /*
    @获取硬件的信息
    @return efc_dec_harf_info 硬件信息结构体
    */
    virtual void get_hard_info(efc_cmd_harf_info& info) = 0;
    
    /*
    @获取硬件中成功注册的合约，在正常start后才能从硬件获取
    @param symbols 存放合约名数组缓存
    @param num_symbol 返回获取到的合约个数
    */
    virtual bool get_regist_symbol(efh_cmd_symbol symbols[EFH_CMD_MAX_SYMBOL], int &num_symbol) = 0;
    
    /*
    @启动接口，开始从硬件接收期权期货数据
    */
    virtual bool start_efh_cmd() = 0;

    /*
    @停止接收数据
    */
    virtual bool stop_efh_cmd() = 0;
};