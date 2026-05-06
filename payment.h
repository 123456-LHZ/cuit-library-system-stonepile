#pragma once
#include "data.h"

#define PAYMENT_EXPIRE_SECONDS 300

void payment_set_next_id(int next_id);
const char *payment_status_text(int status);
void payment_refresh_order_status(PaymentOrder *order);
int payment_menu(void);
int list_my_payment_orders(void);
int list_all_payment_orders(void);
