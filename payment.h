#pragma once
#include "data.h"

/*
 * 模块：支付订单（模拟支付、订单列表、过期刷新）
 */
#define PAYMENT_EXPIRE_SECONDS 300

/* 写入订单与 payments.txt 的支付方式标识（须与历史数据一致） */
#define PAYMENT_STORE_ID_ALIPAY  "Alipay"
#define PAYMENT_STORE_ID_WECHAT  "WeChat"
#define PAYMENT_STORE_ID_BANK    "BankCard"

void payment_set_next_id(int next_id);//设置下一个ID
const char *payment_status_text(int status);//获取支付状态文本
/** 将订单中存储的支付方式标识转为界面展示名（与 g_payment_methods 一致）；未知则原样返回。 */
const char *payment_method_label_for_stored(const char *stored_id);//将订单中存储的支付方式标识转为界面展示名
void payment_refresh_order_status(PaymentOrder *order);//刷新订单状态
int payment_menu(void);//支付菜单
int list_my_payment_orders(void);//列出我的支付订单
int list_all_payment_orders(void);//列出所有支付订单
