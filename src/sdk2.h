/*
 * Author: zw
 * Date: 2025-01-05
 * Description: 今天搬了什么砖
 */

#ifndef SDK2_H
#define SDK2_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
#define MARKET_API_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)

#define MARKET_API_EXPORT __attribute__((visibility("default")))
#else

#define MARKET_API_EXPORT
#endif

class Config;
struct market_sdk2;

/**
 * @brief 获取当前 SDK2 API 的版本信息。
 *
 * 此函数返回一个字符串，表示当前 SDK2 API 的版本号。
 * 版本信息通常包括主版本号、次版本号和修订号。
 *
 * @return 一个常量字符串，包含 SDK2 API
 * 的版本信息。返回的字符串不应被修改或释放。
 */
MARKET_API_EXPORT const char* market_api_version();

/**
 * @file sdk2.h
 *
 * @brief 市场数据处理 API 头文件
 *
 * 本文件提供了与市场数据处理系统交互所需的 API。SDK2 API
 * 允许用户创建、配置并管理
 * 市场数据流，适用于金融应用程序。它包含了市场数据的管理、合约号处理以及错误码管理等功能。
 *
 * ## 主要功能
 * - 初始化并配置 Market API。
 * - 管理市场数据处理循环。
 * - 错误码管理和错误描述获取。
 * - 处理金融市场合约号和配置。
 *
 * ## 错误码及描述
 * SDK2 API 定义了一系列与市场数据处理、合约号管理以及系统错误相关的错误码。
 * 这些错误码用于在 API 各个操作中指示操作的结果。
 * 错误码的完整列表可以在下方的错误描述表中找到。
 */

/**
 * @brief 错误码和描述表。
 *
 * 本表列出了 SDK2 API 中使用的错误码及其对应的描述。
 * 每个错误码与某种类型的错误相关联，例如网络问题、配置错误或市场合约号处理错误。
 *
 * @note 错误码在 API 函数执行时返回，用以指示操作结果。
 */

/**
 * +-------+-------------------------------+-----------------------------------------+
 * | Code  | Error Code                    | Description |
 * +-------+-------------------------------+-----------------------------------------+
 * |   0   | OK                            | OK | |   1   |
 * ERROR_INVALID_CONFIGURATION   | Invalid configuration                   | |
 * 2   | ERROR_NETWORK_ERROR            | Network error | |   3   |
 * ERROR_TIMEOUT_ERROR            | Timeout error                           | |
 * 4   | ERROR_UNINITIALIZED            | Uninitialized error | |   5   |
 * ERROR_UNKNOWN_ERROR            | Unknown error                           | |
 * 6   | SYMBOL_UPDATED                 | Symbol already exists, updated | |   7
 * | SYMBOL_INVALID                 | Invalid symbol                          |
 * |   8   | SYMBOL_UNKNOWN                 | Unknown symbol-related error | |
 * 9   | ERROR_BUFFER_ALLOCATION_FAILED | Buffer allocation failed | |  10   |
 * ERROR_BUFFER_FULL              | Buffer full                             | |
 * 11   | ERROR_STREAM_READ              | Stream read error | |  12   |
 * ERROR_STREAM_WRITE             | Stream write error                      | |
 * 13   | ERROR_GATE_ALREADY_OPEN        | Gate already open | |  14   |
 * ERROR_GATE_ALREADY_CLOSED      | Gate already closed                     | |
 * 15   | ERROR_GATE_WAIT_TIMEOUT        | Gate wait timeout | |  16   |
 * ERROR_GATE_OPERATION_FAILED    | Gate operation failed                   |
 * +-------+-------------------------------+-----------------------------------------+
 *
 * 说明:
 * 错误码会在返回时转换为负值，以便与系统错误码区分。
 * 例如，ERROR_INVALID_CONFIGURATION（1）会变成 -1。
 */

/**
 * @brief 使用提供的配置初始化市场 API。
 *
 * 此函数通过初始化必要资源并应用给定配置来设置 Market API 实例。
 * 配置应包括连接参数、身份验证细节或其他环境设置。如果配置为 NULL，
 * 则使用默认配置进行初始化。
 *
 * @param api 指向 market_sdk2 实例的指针，用于保存初始化后的 Market API 实例。
 * @param config 指向包含市场 API 初始化设置的 Config 结构体指针。
 *               如果为 NULL，则使用默认配置进行初始化。
 *
 * @return 成功初始化返回 0，失败返回非零错误码。
 */
MARKET_API_EXPORT
market_sdk2* market_api_create(Config* config);

/**
 * @brief 启动 Market API 的主行情数据处理循环。
 *
 * 此函数进入 Market API 的主行情数据处理循环，持续处理传入的行情数据
 * （如价格变动、成交量等）。当行情数据发生变化时，用户定义的处理函数
 * handler 会被调用，并将行情数据及其大小作为参数传递给 handler。
 *
 * @param api 指向 market_sdk2 实例的指针，用于启动数据处理循环。
 * @param handler 用户定义的行情数据处理函数，接受以下参数：
 *                - char* market_data: 指向行情数据的指针。
 *                - int size: 行情数据的大小（字节数）。
 *                - void* arg: 用户自定义参数，用于传递额外的上下文信息。
 * @param arg 传递给处理函数的用户自定义参数。
 *
 * @return 成功执行返回 0，失败返回非零错误码。
 */
MARKET_API_EXPORT
int market_api_run_loop(market_sdk2* api, void (*handler)(char*, int, void*),
                        void* arg);

/**
 * @brief 退出并清理 Market API 资源。
 *
 * 此函数停止 Market API 的运行，执行必要的清理操作，并释放操作过程中
 * 分配的资源。当应用程序不再需要使用 Market API 时，应调用此函数以
 * 确保资源被正确释放。
 *
 * @param api 指向 market_sdk2 实例的指针，该实例将在此函数中被清理。
 *
 * @return 成功清理返回 0，失败返回非零错误码。
 */
MARKET_API_EXPORT
int market_api_exit(market_sdk2* api);

/**
 * @brief 销毁 Market API 实例并释放内存。
 *
 * 此函数销毁 Market API 实例，释放所有分配的内存。调用此函数后，传入的
 * market_sdk2 指针将不再有效，无法再访问该实例。
 *
 * @param api 指向 market_sdk2 实例的指针，该实例将在此函数中被销毁。
 *
 * @return 成功销毁返回 0，失败返回非零错误码。
 */
MARKET_API_EXPORT
int market_api_destroy(market_sdk2* api);

/**
 * @brief 提供给定错误码的可读错误信息。
 *
 * 此函数返回一个字符串，描述与指定错误码对应的错误信息。
 * 错误码通常是 errno 值。返回的字符串可用于调试或向用户显示错误信息。
 *
 * @param code 错误码，通常为 errno 值。
 *
 * @return
 * 一个常量字符串，包含与错误码相关联的错误信息。返回的字符串不应被修改或释放。
 */
MARKET_API_EXPORT
const char* market_api_strerror(int code);

/**
 * @brief 创建一个新的 Config 实例。
 *
 * 此函数用于创建并初始化一个新的 Config 实例。
 * 创建的实例将用于存储配置信息，返回指向该实例的指针。
 *
 * @param path 配置文件的路径。
 * @return 如果成功，返回指向新的 Config 实例的指针；否则，返回 NULL。
 */
MARKET_API_EXPORT struct Config* config_create(const char* path);

/**
 * @brief 向 Config 实例添加或更新合约号。
 *
 * 此函数将指定的合约号添加到 Config 实例中。如果合约号已存在，
 * 则会更新该合约号的信息。Config 实例用于存储配置信息。
 *
 * @param config 指向要添加或更新合约号的 Config 实例的指针。
 * @param symbol 要添加或更新到 Config 实例中的合约号。
 *
 * 可能的返回状态：
 * - 0: 成功添加新合约号
 * - -6 (SYMBOL_UPDATED): 合约号已存在并已更新
 * - -7 (SYMBOL_INVALID): 无效的合约号（如空值）
 * - -8 (SYMBOL_UNKNOWN): 未知的合约号相关错误
 */
MARKET_API_EXPORT int add_or_update_symbol(Config* config, const char* symbol);

/**
 * @brief 销毁一个 Config 实例。
 *
 * 此函数用于销毁并释放一个 Config 实例所占用的内存。
 * 调用此函数后，传入的 Config 指针将不再有效。
 *
 * @param config 指向要销毁的 Config 实例的指针。
 */
MARKET_API_EXPORT void config_destroy(Config* config);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // SDK2_H