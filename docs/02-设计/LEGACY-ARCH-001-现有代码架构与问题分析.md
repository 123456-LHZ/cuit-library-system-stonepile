# LEGACY-ARCH-001 — 现有代码架构与问题分析

| 文档属性 | 内容 |
|----------|------|
| **文档编号** | LEGACY-ARCH-001 |
| **名称** | Legacy 代码架构、运行逻辑、变量生命周期与问题清单 |
| **版本** | 测试版 |
| **分析对象** | 项目根目录 Legacy C 源码（`version1,0` / `rewrite` 分支当前树） |
| **下游文档** | [SRS-LMS-001](../01-需求/SRS-LMS-001-软件需求规格说明书.md)、[ERR-LMS-001](./ERR-LMS-001-错误码与异常处理规范.md) |
| **文档性质** | **前期现状分析**（仅文档，不改代码） |
| **编制日期** | 2026-07-31 |

---

## 1. 文档目的与阅读顺序

> **完整正文（优缺点、运行逻辑、数据生命周期）已并入 [SRS-LMS-001 §2](../01-需求/SRS-LMS-001-软件需求规格说明书.md#2-现有系统说明旧版)**。本文档保留问题编号、依赖图等设计侧索引，并与 §2 同步维护。

本文在编写/修订 **SRS** 之前，对现有代码做**自底向上**的完整整理：

1. **整体架构**：程序做什么、怎么跑起来。  
2. **按运行逻辑拆模块**：每个菜单/功能在调用链中的位置。  
3. **变量与数据生命周期**：字段何时创建、谁修改、何时失效。  
4. **问题与漏洞清单**：作为 rewrite 需求与非功能约束的来源。

**建议阅读顺序：**

```mermaid
flowchart LR
    A[LEGACY-ARCH-001<br/>本文] --> B[SRS-LMS-001<br/>需求基线]
    B --> C[ERR-LMS-001<br/>错误码设计]
    C --> D[STD-LMS-001<br/>验收]
```

---

## 2. 【旧版】整体架构（现状）

> 架构详述见 **[SRS §2](../01-需求/SRS-LMS-001-软件需求规格说明书.md#2-现有系统说明旧版)**；重构目标版架构见 [SRS §3](../01-需求/SRS-LMS-001-软件需求规格说明书.md#3-总体描述重构目标版)。

### 2.1 【旧版】架构形态

Legacy **不是分层架构**，而是 **「全局状态 + 多链表/哈希 + 四 txt 文件」** 的单体控制台程序：

```mermaid
flowchart TB
    subgraph app [Legacy 单体控制台程序]
        MAIN[main.c<br/>入口 · 一级菜单 · admin 聚合]
        UI[common.c<br/>样式 · 表格 · 输入 · 哈希工具]
        subgraph biz [业务模块 混在 .c 内]
            ACC[account]
            BK[book + list 在 stats]
            BR[borrow · record]
            PAY[payment]
            DS[data_stats]
            SM[system_maintenance]
        end
        subgraph state [全局状态]
            GL[globals.c/h<br/>链表头 · 哈希 · 计数 · current_user]
            DH[data.h<br/>Book · Account · BorrowRecord · PaymentOrder]
        end
        FIO[file_io.c<br/>load_all_data / save_all_data / 堆释放]
    end

    subgraph disk [四 txt 文件]
        T1[account.txt]
        T2[book.txt]
        T3[records.txt]
        T4[payments.txt]
    end

    FIO <-->|读写| disk
    biz -->|内存中互相改字段| state
    BR -.->|borrow_record 驱动重算| ACC
    BR -.->|borrow_record 驱动重算| BK
    MAIN --> UI --> biz --> state --> FIO
```

### 2.2 程序作用（一句话）

管理图书、账户、借阅记录与模拟支付订单；数据在内存链表中操作，退出时写回四个 txt。

### 2.3 【Legacy 现有版本】唯一运行主路径

```mermaid
flowchart TD
    START([main]) --> INIT[common_init_console_style]
    INIT --> LOAD[load_all_data<br/>static already_loaded 仅首次]
    LOAD --> MENU[main_menu<br/>阻塞循环直到选 0]
    MENU --> SAVE[save_all_data]
    SAVE --> FREE[program_release_heap_memory]
    FREE --> END([退出])
```

**运行期特点：**

- 无数据库；无 Service 边界；**所有模块通过 `globals.h` extern 共享状态**。  
- 除退出外，`payment.c` 等也会在业务中途调用 `save_all_data()`。  
- 会话状态：`Account *current_user`（裸指针）。

---

## 3. 源码模块清单（22 文件）

| 文件 | 职责 | 关键全局/外部依赖 |
|------|------|-------------------|
| `main.c` | 入口、主菜单、管理员聚合菜单 | file_io, account, borrow, book, data_stats, system_maintenance |
| `globals.h/c` | 链表头、哈希桶、计数、`current_user`、逾期数组 | data.h |
| `data.h` | 四实体 struct 与枚举 | — |
| `errcodes.h` | 扁平错误码 -1～-14 | — |
| `common.h/c` | 控制台 UI、DJB2 哈希、链表工具 | **反向依赖 account.h**（菜单顶栏） |
| `file_io.h/c` | 四文件读写、加载重算、堆释放 | globals, account, book, record, payment |
| `account.h/c` | 注册登录、权限、管理员账户 CRUD | globals, current_user |
| `book.h/c` | 图书 CRUD、ISBN 查找、book_menu | globals, account（权限） |
| `borrow.h/c` | 借还、借阅查询、读者/管理员借阅菜单 | book, record, account, payment, globals |
| `record.h/c` | 借阅记录创建/归还、罚金、逾期数组 | globals |
| `payment.h/c` | 订单、模拟支付、写盘 | file_io（save_all_data）, record, account |
| `data_stats.h/c` | 统计报表；**实现 `list_books()`** | book, borrow, globals |
| `system_maintenance.h/c` | 健康检查、备份、清理记录、改密 | file_io, record, account |

**磁盘文件：** `account.txt`、`book.txt`、`records.txt`、`payments.txt`

---

## 4. 菜单与调用逻辑（按用户操作路径）

### 4.1 一级菜单（`main_menu`）

| 选项 | 入口 | 前置条件 |
|------|------|----------|
| 1 | `account_menu()` | 无 |
| 2 | `borrow_menu()` | 部分子功能需登录 |
| 3 | `admin_operation_menu()` | `account_require_admin()` |
| 0 | 退出 → `save_all_data` | — |

### 4.2 账户（`account_menu`）

| 功能 | 核心函数 | 修改的全局/实体 |
|------|----------|-----------------|
| 注册 | `register_account` | 新建 Account → 链表+哈希；`account_count++` |
| 登录 | `login_account` | **`current_user = found`** |
| 登出 | `logout_account` | **`current_user = NULL`** |
| 改密 | `update_account_password` | 当前用户 `password` 字段 |

### 4.3 借阅（`borrow_menu`）

| 功能 | 核心函数 | 依赖链 |
|------|----------|--------|
| 借书 | `borrow_book` → `create_borrow_record` | 书/账户计数 + 四条链插入 |
| 还书 | `return_book` → `finalize_return_record` | 更新 record、account.fine、计数 |
| 我的记录 | `list_my_borrow_records` | 遍历 `current_user->borrow_list` |
| 搜索/列表 | `search_book_by_keyword` / `list_books(0)` | `list_books` 实现在 **data_stats.c** |
| 读者统计 | `data_stats_reader_menu` | 读全局链表 |
| 支付 | `payment_menu` | payment + 可能 `save_all_data` |

### 4.4 管理员（`admin_operation_menu`）

| 子菜单 | 模块 | 权限门控 |
|--------|------|----------|
| 图书 | `book_menu` | `account_require_admin` |
| 账户 | `account_admin_menu` | 同上 |
| 借阅 | `admin_borrow_menu` | 同上 |
| 统计 | `data_stats_menu` | 同上 |
| 维护 | `system_maintenance_menu` | 同上 |

---

## 5. 内存数据模型

### 5.1 四类实体与「事实源 / 派生」分类

| 实体 | 应作为事实的字段 | **派生/冗余**（可从 records 重算） |
|------|------------------|-------------------------------------|
| **BorrowRecord** | id, account*, book*, borrow_time, return_time, is_returned, fine（还书后确定） | —（**借阅业务唯一事实源**） |
| **Account** | username, password, id, role, borrow_limit | `fine`, `current_borrow_count`, `total_borrow_count` |
| **Book** | isbn, title, author, publisher, category, total | `borrowed`, `borrow_count` |
| **PaymentOrder** | 订单快照字段 | username 等为下单快照，不随改名更新 |

### 5.2 【Legacy 现有版本】链表与哈希（每个 BorrowRecord 挂 4 条链）

```mermaid
flowchart TB
    BRH[borrow_record_head<br/>全局双向链] --> R1[BorrowRecord] --> R2[…]
    BKT[borrow_buckets id<br/>按 record id 哈希] --> R1
    ABL[account→borrow_list<br/>按账户索引] --> R1
    BBL[book→borrow_list<br/>按图书索引] --> R1
```

**作用：** 加速查找；**代价：** 插入/删除必须同步维护四处指针，任一处遗漏即不一致。

### 5.3 全局变量生命周期概览

| 变量 | 创建/初始化 | 运行期 | 销毁 |
|------|-------------|--------|------|
| `book_head` 等链表 | `load_*` 或 CRUD 时 malloc | 全程 | `program_release_heap_memory` |
| `*_buckets[64]` | 插入时挂链 | 全程 | 释放后 `memset` 清零 |
| `account_count` 等 | 随插入递增 | CRUD、清理时可能递减 | 随进程结束 |
| `current_user` | 登录赋值 | 登出/删账户/释放堆时 NULL | 不拥有对象生命周期 |
| `g_overdue_array` | `overdue_array_rebuild` malloc | 查询逾期前重建 | `overdue_array_free` / 程序退出 |
| `borrow_record_count` | 加载时计数；借书 ++ | **用作新 ID** | 清理已还记录时 `--`（见问题） |

---

## 6. 【Legacy 现有版本】持久化运行逻辑（`file_io.c`）

### 6.1 【Legacy 现有版本】加载顺序与副作用

```mermaid
flowchart TD
    LOAD[load_all_data] --> L1[1 load_account_data<br/>account_head · account_buckets]
    L1 --> L2[2 load_book_data<br/>book_head · book_buckets]
    L2 --> L3["3 load_record_data<br/>清零 account/book 派生与子链<br/>逐条挂 record 并重算派生"]
    L3 --> L4[4 load_payment_order_data]
```

### 6.2 `load_record_data` 重算规则（核心）

对**每条** `BorrowRecord`：

1. 忽略文件中的 fine，用 `calc_fine_from_times(borrow_time, end_time)` 重算（30 天免费，1 元/天）。  
2. **未还：** `end_time = now` → 更新 `account.current_borrow_count++`、`book.borrowed++`。  
3. **已还：** `account.fine += rec.fine`；`current_borrow_count` / `borrowed` 不加。  
4. **全部：** `total_borrow_count++`、`book.borrow_count++`。

**结论：** `account.txt` / `book.txt` 里的计数与 fine **不是持久化真相**；**records.txt 才是**。加载 account/book 后会被覆盖。

### 6.3 【Legacy 现有版本】保存顺序

```mermaid
flowchart LR
    S1[save_account_data] --> S2[save_book_data]
    S2 --> S3[save_record_data]
    S3 --> S4[save_payment_order_data]
```

各步从链表尾沿 `prev` 逆序写入，保持历史顺序习惯。

---

## 7. 按功能细化的运行逻辑与变量检查

### 7.1 【Legacy 现有版本】借书（`borrow_book` → `create_borrow_record`）

**调用链：**

```mermaid
flowchart TD
    BB[borrow_book isbn] --> CU[account_get_current_user<br/>current_user]
    CU --> FIND[find_book_by_isbn]
    FIND --> VAL{校验<br/>库存 · 借阅上限 · 未还重复}
    VAL --> MALLOC[malloc BorrowRecord]
    MALLOC --> CREATE[create_borrow_record]
```

**`create_borrow_record` 内变量变更：**

| 变量 | 变更 | 一致性要求 |
|------|------|------------|
| `borrow_record_count` | ++，并格式化为 `record->id` | 与 max(id) 无校验 |
| `record->borrow_time` | `time(NULL)` | — |
| `account->current_borrow_count` | ++ | 应等于该账户未还 record 数 |
| `account->total_borrow_count` | ++ | 历史累计 |
| `book->borrowed` | ++ | 应等于该书未还 record 数 |
| `book->borrow_count` | ++ | 历史累计 |
| 四条链 | push_front | 必须全部成功，否则 rollback |

**Legacy 问题：** `borrow_book` 在 return 码**之前**已 `common_style_println(ERROR, …)`，违反「码与 UI 分离」。

### 7.2 还书（`return_book` → `finalize_return_record`）

| 变量 | 变更 |
|------|------|
| `record->is_returned` | 1 |
| `record->return_time` | now |
| `record->fine` | 按逾期公式计算 |
| `account->fine` | += fine |
| `account->current_borrow_count` | -- |
| `book->borrowed` | -- |

**未还期间：** 展示罚金可能用 `borrow_record_display_fine` **实时重算**，与 `record->fine` 字段可能不一致（尚未还书时 fine 字段可能被 load 时算过）。

### 7.3 登录会话（`current_user`）

| 阶段 | 状态 |
|------|------|
| 进程启动 | `NULL` |
| `login_account` 成功 | 指向 `account_head` 链中某节点 |
| 切换用户 | 提示后替换指针 |
| `delete_account` / 堆释放 | 若指向被删账户则置 `NULL` |
| 风险 | **裸指针**，无引用计数；`g_builtin_default_account` 可能与文件 admin 不是同一对象 |

### 7.4 支付（`payment.c`）

- 创建订单：快照 `account_id`、`username`、`record_id`（或 `"ALL"`）。  
- 支付成功：改 `account->fine`、`record->fine`（多笔），调用 **`save_all_data()`**。  
- 与 `load_record_data` 重算逻辑**交叉**：磁盘 account.fine 与 record.fine 可能再次不一致。

### 7.5 维护：清理已还记录（`cleanup_returned_records`）

- 从全局链、哈希、account/book 子链**删除**已还 record。  
- **`borrow_record_count--`**，但不重排 ID。  
- **不减少** `book->borrow_count` / `account->total_borrow_count`（历史统计保留）— 与设计意图可能一致，但与计数语义需文档化。  
- 再次借书时 ID 用 `borrow_record_count++` 生成 → **可能与已存在 ID 冲突**（严重）。

---

## 8. 关键字段完整生命周期表

### 8.1 `Book.borrowed`

| 阶段 | 值来源 |
|------|--------|
| 读 book.txt | 文件字段 |
| load_record 结束 | **被清零后**按未还 record 重算 |
| 借书 | `create_borrow_record` ++ |
| 还书 | `finalize_return_record` -- |
| 保存 | 写入 book.txt |
| rewrite 目标 | **不落库**，SQL `COUNT` 派生 |

### 8.2 `Account.fine`

| 阶段 | 值来源 |
|------|--------|
| 读 account.txt | 文件字段 |
| load_record | **清零**后仅累加**已还** record 的 fine |
| 还书 | `finalize_return_record` += |
| 支付 | `payment` 减少 record/account fine |
| 未还逾期 | **不计入** account.fine，直到还书 |
| rewrite 目标 | 由已还 record + 支付状态派生 |

### 8.3 `BorrowRecord.id`

| 阶段 | 值来源 |
|------|--------|
| 新建 | `snprintf("%06d", borrow_record_count)` **用后递增** |
| 加载 | 来自 records.txt |
| 清理已还 | 记录删除，`borrow_record_count--` |
| 风险 | 新 ID 与历史 ID **可能重复** |

### 8.4 `borrow_record_count`

| 阶段 | 含义漂移 |
|------|----------|
| 设计意图模糊 | 既是「节点个数」又是「ID 生成器」 |
| cleanup 后 | 减少但 max(id) 不变 → ID 冲突 |

---

## 9. 模块依赖与耦合

### 9.1 【Legacy 现有版本】依赖图（编译/链接层）

```mermaid
flowchart TD
    MAIN[main] --> FIO[file_io]
    MAIN --> ACC[account]
    MAIN --> BK[book]
    MAIN --> BR[borrow]
    MAIN --> DS[data_stats]
    MAIN --> SM[system_maintenance]

    FIO --> PAY[payment]
    FIO --> REC[record]
    FIO --> BK
    FIO --> ACC
    PAY -.->|save_all_data 循环| FIO

    COM[common] -.->|反向依赖| ACC

    BR --> DS
    DS --> BR
    BK -.->|list_books 声明| DS
```

### 9.2 耦合类型归纳

| 类型 | 示例 |
|------|------|
| 全局状态耦合 | 所有业务读写在 `globals` |
| 数据冗余耦合 | Account/Book 派生字段与 Record 双轨 |
| 模块边界错位 | `list_books` 归属 stats 而非 book |
| 循环调用 | file_io ↔ payment |
| UI 与业务混合 | borrow/account 内 printf + return err |

---

## 10. 问题与漏洞清单

### 10.1 架构级（P0 — rewrite 必须解决）

| ID | 问题 | 影响 |
|----|------|------|
| ARCH-01 | 无分层；UI/业务/存储混在同一 .c | 无法单测、无法换 MySQL |
| ARCH-02 | 全局 extern 状态 | 并发/重入不可能；隐藏数据流 |
| ARCH-03 | 四链 + 哈希同步维护 | 插入/删除易漏链，难验证 |
| ARCH-04 | 派生字段持久化到 txt | 与 records 事实源冲突，load 时覆盖 |

### 10.2 数据一致性（P0）

| ID | 问题 | 触发场景 |
|----|------|----------|
| DATA-01 | `borrow_record_count` 作 ID 生成且 cleanup 递减 | 清理后新借书 ID 重复 |
| DATA-02 | load 忽略 record 文件 fine，运行时重算 | 与 save 写回 fine 往返不一致 |
| DATA-03 | 未还罚金：展示实时算 vs record.fine 字段 | 同一 record 两个罚金视图 |
| DATA-04 | payment 改 fine 与 load 重算逻辑交叉 | 支付后/重启后罚金口径不一 |
| DATA-05 | cleanup 不更新 total_borrow_count 等 | 统计与记录条数长期偏离 |

### 10.3 逻辑/业务（P1）

| ID | 问题 | 位置 |
|----|------|------|
| LOGIC-01 | 借书重复返回 `ERR_DUPLICATE` 而非 `ERR_BOOK_BORROWED` | borrow.c |
| LOGIC-02 | `ERR_BORROWED`(-3) 与 `ERR_BOOK_BORROWED`(-14) 语义重叠 | errcodes.h |
| LOGIC-03 | 管理员可借书，统计混入管理员行为 | 业务规则 |
| LOGIC-04 | 二元 role，无账户冻结/禁借 | account |
| LOGIC-05 | 罚金公式在 file_io 与 record 重复实现 | DRY 违反 |

### 10.4 安全与健壮性（P1）

| ID | 问题 | 说明 |
|----|------|------|
| SEC-01 | 密码明文存储于 account.txt | rewrite 需 bcrypt |
| SEC-02 | `current_user` 裸指针 | 释放后误用 UAF 风险 |
| SEC-03 | 固定宽度 txt 解析 | 边界/非法行处理分散 |

### 10.5 可维护性（P2）

| ID | 问题 |
|----|------|
| MAINT-01 | file_io.h 注释文件名与真实文件名不一致 |
| MAINT-02 | find_account_by_id 线性扫描 |
| MAINT-03 | Service 层打印与错误码双轨 |

---

## 11. 现状 → SRS rewrite 映射

| Legacy 现状 | SRS/rewrite 对策 |
|-------------|------------------|
| 四 txt + 全局链 | MySQL 表；`borrow_records` 为事实源（SRS §4） |
| Account/Book 派生字段 | 不持久化；查询派生（SRS §4.4） |
| 四链指针 | 无侵入式指针；FK + JOIN |
| 扁平错误码 | SRS §9 分段码 + ERR-LMS-001 生命周期 |
| 二元 role | SRS §7（已知简化；可后续扩展） |
| file_io 加载重算 | 迁移工具 + 对账 DM-06 |
| common→account 反向依赖 | UI 层独立；会话由 service 提供 |

---

## 12. 修订历史

| 版本 | 日期 | 说明 |
|------|------|------|
| 测试版 | 2026-07-31 | 章节标题标注【Legacy 现有版本】；交叉引用 SRS 目标态 |
| 测试版 | 2026-07-31 | 全文示意图改为 Mermaid |
| 测试版 | 2026-07-31 | 初版：架构、菜单逻辑、变量生命周期、问题清单 |
