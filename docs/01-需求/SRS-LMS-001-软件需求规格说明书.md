# 图书管理系统 — 软件需求规格说明书（SRS）

| 文档属性 | 内容 |
|----------|------|
| **文档编号** | SRS-LMS-001 |
| **文档名称** | 软件需求规格说明书（Software Requirements Specification） |
| **产品名称** | 图书管理系统（Library Management System，LMS） |
| **版本号** | 测试版 |
| **Git 分支** | `rewrite`（自 `version1,0` 分出） |
| **关联文档** | [STD-LMS-001](../03-测试/STD-LMS-001-软件测试需求说明书.md)（`docs/03-测试/` 独立 Git 仓库） |
| **编制** | 刘昊卓 |
| **审核** | 刘昊卓 |
| **批准** | 刘昊卓 |
| **编制日期** | 2026-07-29 |
| **密级** | 公开 |

---

## 修订历史

| 版本 | 日期 | 修订人 | 修订说明 | 审核人 |
|------|------|--------|----------|--------|
| 测试版 | 2026-07-31 | 刘昊卓 | 权限采用方案 B：§8 权限位、FR-006/007、BR-010～013、accounts.permissions | 刘昊卓 |
| 测试版 | 2026-07-31 | 刘昊卓 | 新增 §2 现有系统（旧版）专章；原 §2 顺延为 §3 | 刘昊卓 |
| 测试版 | 2026-07-31 | 刘昊卓 | §2.1 按【Legacy 现有版本】/【重构目标版】分列标题与对照图 | 刘昊卓 |
| 测试版 | 2026-07-31 | 刘昊卓 | 全文示意图改为 Mermaid（flowchart / sequence / erDiagram） | 刘昊卓 |
| 测试版 | 2026-07-31 | 刘昊卓 | §2.1 扩充：语境图、部署、分层、时序、菜单树、ER 图 | 刘昊卓 |
| 测试版 | 2026-07-31 | 刘昊卓 | 建立需求依据链：引用 LEGACY-ARCH-001；§1.7 文档体系 | 刘昊卓 |
| 测试版 | 2026-07-29 | 刘昊卓 | §10 扩充：错误码体系、完整码表、生命周期、FR 追溯 | 刘昊卓 |

---

## 目录

1. [引言](#1-引言)
2. [现有系统说明（旧版）](#2-现有系统说明旧版)
3. [总体描述（重构目标版）](#3-总体描述重构目标版)
4. [具体需求](#4-具体需求)
5. [数据需求](#5-数据需求)
6. [业务规则](#6-业务规则)
7. [用例规格](#7-用例规格)
8. [角色与权限矩阵](#8-角色与权限矩阵)
9. [状态与生命周期](#9-状态与生命周期)
10. [错误与异常处理](#10-错误与异常处理)
11. [相关文档与仓库划分](#11-相关文档与仓库划分)
12. [需求追溯矩阵](#12-需求追溯矩阵)
13. [附录](#13-附录)

---

## 1. 引言

### 1.1 编写目的

本文档旨在：

- 明确图书管理系统（LMS）的**功能需求、数据需求与非功能需求**，作为 `rewrite` 分支重构的**需求基线**；
- 规定 **C/C++ + MySQL** 技术路线下的分层架构与数据单元边界；
- 为设计（模块划分、Schema）、开发、测试与验收提供可追溯输入。

**需求依据：** 本文档中的重构目标均来自对旧版源码的完整分析，见 **§2**（现有系统说明）及 [LEGACY-ARCH-001 §11](../02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md#11-现状--srs-rewrite-映射)。

**预期读者：** 指导教师、评审人员、开发人员（本人）。

### 1.2 项目背景

| 项 | 说明 |
|----|------|
| 项目名称 | 图书管理系统（工程实践） |
| 旧版现状 | 控制台 C 程序；约 11×`.c` / 12×`.h`；txt 四文件 + 内存链表（**详见 §2**） |
| 旧版持久化 | `account.txt`、`book.txt`、`records.txt`、`payments.txt` |
| 建设目标 | 降低**数据单元耦合**与**模块耦合**；MySQL 替代 txt；UI / Service / DB 分层 |
| 运行平台 | **Windows 10 / Windows 11**（x64）；本机 **MySQL 8.x** |
| 不在本期 | Linux/macOS 移植；Web 前端；Go 语言；微服务；多馆/预约 |

### 1.3 范围

#### 1.3.1 范围内

| 编号 | 范围项 |
|------|--------|
| IN-01 | 账户：注册、登录、会话、改密、管理员维护用户、**权限位配置** |
| IN-02 | 图书：检索、详情、管理员增删改查 |
| IN-03 | 借阅：借书、还书、个人记录、逾期展示、管理员全量/条件查询 |
| IN-04 | 支付：模拟支付（Alipay / WeChat / BankCard）、订单列表 |
| IN-05 | 统计：读者概要四项、管理员报表与 Top 排行 |
| IN-06 | 维护：健康检查、备份、清理已还记录（可选）、txt→MySQL 迁移 |
| IN-07 | MySQL 持久化、`schema_version`、外键与事务 |

#### 1.3.2 范围外

| 编号 | 排除项 | 说明 |
|------|--------|------|
| OUT-01 | Web / REST API | 后续版本 |
| OUT-02 | 真实第三方支付 | 本期为模拟确认 |
| OUT-03 | 多分馆、预约排队 | 后续版本 |
| OUT-04 | 跨平台非 Windows | 本期不保证 |
| OUT-05 | 完整 RBAC 多表（方案 C） | 本期采用 **方案 B 权限位**；角色-权限表留后续版本 |

### 1.4 术语、缩略语与定义

| 术语/缩略语 | 定义 |
|-------------|------|
| LMS | Library Management System，图书管理系统 |
| SRS | Software Requirements Specification |
| 旧版 | 重构前 txt + 内存链表版本（`version1,0` 等分支） |
| FR / NFR / BR / UC | 功能需求 / 非功能需求 / 业务规则 / 用例 |
| ERR-RQ | 错误处理体系需求（§10） |
| LMS_ERR_* | 重构目标错误码宏名（§10.3） |
| 旧版 ERR_* | 旧版扁平错误码（§10.4，`-1`～`-14`） |
| 读者 | `role = 0`；读者能力由代码内 **默认权限包** 提供，一般不写 `permissions` |
| 管理员 | `role = 1`；须具备 `permissions` 中相应 **权限位** 方可执行管理操作 |
| 权限位 | `permissions`（`INT UNSIGNED`）按位表示能力；见 **§8.2** |
| 超管 | `is_superuser = 1` 视为拥有全部权限位；内置 admin 须为超管 |
| 在借 | `borrow_records.return_time IS NULL` |
| 可借册数 | `total_copies − 当前在借数量`（**派生，不落库**） |
| 事实源 | 借阅业务以 **`borrow_records` 表**为唯一事实来源 |

### 1.5 参考文档

| 编号 | 文档名称 | 版本 |
|------|----------|------|
| REF-01 | IEEE Std 29148-2018 | — |
| REF-02 | GB/T 8567-2006 | — |
| REF-03 | LEGACY-ARCH-001《现有代码架构与问题分析》 | 测试版，**需求输入** |
| REF-04 | 本项目旧版源码 | version1,0 / `rewrite` 当前树 |
| REF-05 | STD-LMS-001《软件测试需求说明书》 | 测试版，见 `docs/03-测试/` |
| REF-06 | ERR-LMS-001《错误码与异常处理规范》 | 测试版，见 `docs/02-设计/` |
| REF-07 | SDD / ADR（待编） | 见 `docs/02-设计/` |

### 1.6 文档约定

| 约定 | 说明 |
|------|------|
| 需求 ID | `FR-` / `NFR-` / `BR-` / `UC-` / `DM-` / `ERR-RQ-`（本 SRS）；`AT-` 见测试需求说明书 |
| 优先级 | **M** 必须 / **S** 应当 / **C** 可选 |
| 状态 | 草案 → 基线 → 变更 |

### 1.7 需求编写方法与文档链（前期研讨）

本 SRS **不是**从菜单凭空罗列功能，而是按以下顺序得出：

```mermaid
flowchart TD
    A[现状分析文档<br/>架构 / 变量 / 问题] --> B[SRS 需求规格<br/>做什么]
    B --> C[错误码规范<br/>生命周期设计]
    C --> D[测试需求说明<br/>怎么验]
    D --> E[设计说明 / 决策记录<br/>编码实现]
```

| 步骤 | 文档 | 回答的问题 |
|------|------|------------|
| ① | **SRS §2**（本文）+ [LEGACY-ARCH-001](../02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md) | 现在代码怎么跑？变量谁改？漏洞在哪？ |
| ② | 本文档 SRS | 重构后必须满足什么？ |
| ③ | [ERR-LMS-001](../02-设计/ERR-LMS-001-错误码与异常处理规范.md) | 错误码如何产生、传播、消除？ |
| ④ | [STD-LMS-001](../03-测试/STD-LMS-001-软件测试需求说明书.md) | 如何验收？ |

**当前阶段：** ①～④ 文档研讨；**源码仍为 旧版实现**，尚未按本 SRS 改造。

---

## 2. 现有系统说明（旧版）

> **本章范围：** 描述 **当前可运行源码**（`version1,0` / `rewrite` 分支旧版源码树：约 11×`.c` + 12×`.h`，四 txt 持久化）。  
> **与后续章节关系：** 本章是重构需求的**事实依据**；**§3** 起为 **重构目标系统**需求，尚未在源码中实现。  
> **设计侧展开：** [LEGACY-ARCH-001](../02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md) 与本章同步维护，侧重问题编号与模块依赖细节。

### 2.1 系统定位与技术概览

| 项 | 说明 |
|----|------|
| 产品形态 | Windows 控制台单体程序（`main.exe`） |
| 语言/标准 | C11，MinGW gcc 编译 |
| 持久化 | 四个固定宽度 txt：`account.txt`、`book.txt`、`records.txt`、`payments.txt` |
| 内存结构 | 全局双向链表 + 64 桶 DJB2 哈希 + **每条借阅记录挂 4 条索引链** |
| 会话 | `Account *current_user` 裸指针，登录后指向堆上账户节点 |
| 架构特征 | **无分层架构**：UI（`common.c` 界面库）、业务、持久化（`file_io.c`）混在同一批 `.c` 中 |
| 业务覆盖 | 账户、图书、借还、模拟支付、统计报表、系统维护（备份/清理/健康检查） |

```mermaid
flowchart TB
    subgraph app [旧版单体程序]
        MAIN[main.c]
        COM[common.c]
        BIZ[account · book · borrow · record<br/>payment · data_stats · system_maintenance]
        GL[globals + data.h]
        FIO[file_io.c]
    end
    TXT[(四 txt 主存储)]
    MAIN --> COM --> BIZ --> GL --> FIO
    FIO <-->|加载 / 保存| TXT
```

### 2.2 综合评价：优点与不足

#### 2.2.1 优点（值得保留或迁移的能力）

| 编号 | 优点 | 说明 |
|------|------|------|
| LEG-PRO-01 | **功能完整** | 覆盖借还、支付、统计、维护等完整图书馆控制台场景，菜单路径清晰 |
| LEG-PRO-02 | **交互体验** | `common.c` 统一控制台样式、表格对齐、UTF-8 显示宽度处理，可读性较好 |
| LEG-PRO-03 | **O(1) 索引** | ISBN / 用户名 / 借阅 ID 哈希查找，百级数据下响应足够 |
| LEG-PRO-04 | **事实源意识** | `load_record_data` 以 `records.txt` 重算派生字段，设计上承认 records 为借阅真相 |
| LEG-PRO-05 | **业务规则集中常量** | `FREE_DAYS=30`、`FINE_PER_DAY=1` 在 `record.h` 声明，便于对照 |
| LEG-PRO-06 | **备份与维护** | `system_maintenance.c` 支持健康检查、时间戳目录备份、清理已还记录 |
| LEG-PRO-07 | **错误码雏形** | `错误码s.h` 扁平负整数返回，部分函数已 `return ERR_*` |
| LEG-PRO-08 | **适合教学演示** | 单进程、无外部 DB 依赖，部署简单，便于理解数据结构 |

#### 2.2.2 不足（重构须解决）

| 编号 | 不足 | 影响 | 关联问题编号 |
|------|------|------|-------------|
| LEG-CON-01 | 无表现层/服务层/数据库层分工 | 无法单测业务、无法替换 MySQL | ARCH-01 |
| LEG-CON-02 | 全局 `extern` 状态 | 数据流隐藏、不可并发 | ARCH-02 |
| LEG-CON-03 | 四链同步维护 | 插入/删除易漏链 | ARCH-03 |
| LEG-CON-04 | 派生字段写 txt 后加载时又被覆盖 | 磁盘与内存口径不一致 | ARCH-04, DATA-02 |
| LEG-CON-05 | `borrow_record_count` 兼作 ID 生成器 | 清理后 ID 可能重复 | DATA-01 |
| LEG-CON-06 | 界面与业务耦合 | `borrow.c` 等先 printf 再 return 码 | MAINT-03 |
| LEG-CON-07 | 密码明文 | `account.txt` 存明文 password | SEC-01 |
| LEG-CON-08 | 模块循环依赖 | `file_io` ↔ `payment`；`common` → `account` | §2.10 |
| LEG-CON-09 | 罚金双视图 | 未还：展示实时算 vs `record.fine` 字段 | DATA-03 |
| LEG-CON-10 | 权限模型过简 | 二元角色，管理功能无法细分 | **重构闭合**：方案 B 权限位（§8） |

### 2.3 程序启动、运行与退出

#### 2.3.1 唯一主路径

```mermaid
flowchart TD
    START([main]) --> INIT[common_init_console_style]
    INIT --> LOAD[load_all_data<br/>static already_loaded  guard]
    LOAD --> MENU[main_menu 菜单阻塞循环]
    MENU -->|选 0| SAVE[save_all_data]
    SAVE --> FREE[program_release_heap_memory]
    FREE --> END([进程退出])
```

| 阶段 | 函数 | 行为 |
|------|------|------|
| 初始化 | `common_init_console_style` | 控制台配色、Win32/ANSI 样式栈 |
| 加载 | `load_all_data` | **仅首次**执行（`static already_loaded`）；顺序见 §2.6.1 |
| 运行 | `main_menu` | 数字菜单循环；子菜单各自阻塞直到返回 |
| 退出 | `save_all_data` → `program_release_heap_memory` | 四文件写回；释放链表、哈希桶、`g_overdue_array`；`current_user=NULL` |

#### 2.3.2 运行期特点

- **中途写盘：** `payment.c` 支付成功等路径会调用 `save_all_data()`，不仅退出时保存。  
- **无事务：** 任一步失败可能导致内存已改但磁盘未刷（或反之），无事务回滚。  
- **单用户会话：** 同一进程仅 `current_user` 一个登录指针；切换用户需先登出或覆盖。

### 2.4 源码目录与模块清单

#### 2.4.1 目录布局

```mermaid
flowchart TB
    ROOT[工程根/]
    ROOT --> C[*.c / *.h 扁平同目录]
    ROOT --> TXT[account · book · records · payments.txt]
    ROOT --> BAK[backup/YYYY-MM-DD_HH-MM-SS/]
    ROOT --> DOC[docs/]
```

#### 2.4.2 模块职责表（22 文件）

| 文件 | 职责 | 读写的全局/实体 |
|------|------|-----------------|
| `main.c` | 入口、`main_menu`、`admin_operation_menu` | 调用各模块菜单 |
| `globals.h/c` | 链表头、哈希桶、计数器、`current_user`、逾期数组 | 全部实体 |
| `data.h` | `Book` / `Account` / `BorrowRecord` / `PaymentOrder` struct | — |
| `错误码s.h` | 扁平错误码 `0`, `-1`～`-14` | — |
| `common.h/c` | 控制台 UI、DJB2 哈希、双向/单向链工具 | **反向依赖** `account.h`（顶栏） |
| `file_io.h/c` | 四文件读写、加载时重算、堆释放 | 全部链表与计数 |
| `account.h/c` | 注册/登录/登出/改密、管理员账户 CRUD | `account_*`, `current_user` |
| `book.h/c` | 图书增删改查、ISBN 查找、`book_menu` | `book_*` |
| `borrow.h/c` | 借还、借阅查询、读者/管理员借阅菜单 | `borrow_*`, 调用 `record` |
| `record.h/c` | 创建/归还记录、罚金、逾期数组 | `borrow_record_*`, 四链 |
| `payment.h/c` | 订单、模拟支付 | `payment_order_*`, `account.fine` |
| `data_stats.h/c` | 统计报表；**实现 `list_books()`** | 读全局链 |
| `system_maintenance.h/c` | 健康检查、备份、清理已还、改密 | `file_io`, `record` |

### 2.5 内存数据模型

#### 2.5.1 四类实体与事实源/派生分类

| 实体 | **事实字段**（应以之为准） | **派生/冗余**（可由 records 重算） |
|------|---------------------------|-----------------------------------|
| **BorrowRecord** | id, account*, book*, borrow_time, return_time, is_returned, fine（还书后） | —（**借阅业务唯一事实源**） |
| **Account** | username, password, id, role, borrow_limit | `fine`, `current_borrow_count`, `total_borrow_count` |
| **Book** | isbn, title, author, publisher, category, total | `borrowed`, `borrow_count` |
| **PaymentOrder** | 订单快照字段 | username 等为下单快照，不随改名更新 |

#### 2.5.2 索引结构（每条 BorrowRecord 挂 4 链）

```mermaid
flowchart TB
    BRH[borrow_record_head 全局链] --> R[BorrowRecord]
    BKT[borrow_buckets 按 id] --> R
    ABL[account→borrow_list] --> R
    BBL[book→borrow_list] --> R
```

插入/删除须同步维护 **全局链 + 哈希 + 账户子链 + 图书子链**；`record.c` 中 `create_borrow_record` / `remove_borrow_record` 负责四路 入链/出链。

#### 2.5.3 全局变量生命周期概览

| 变量 | 创建 | 运行期 | 销毁 |
|------|------|--------|------|
| `book_head` 等主链 | `load_*` 或增删改查时 `malloc` | 全程 | `program_release_heap_memory` |
| `*_buckets[64]` | 插入时挂链 | 全程 | 释放后 `memset` 清零 |
| `account_count` 等 | 插入 ++ | 增删改查、清理 可能 -- | 进程结束 |
| `current_user` | 登录赋值 | 登出/删账户/释堆 → NULL | 不拥有节点生命周期 |
| `g_overdue_array` | `overdue_array_rebuild` | 查询逾期前重建 | `overdue_array_free` |
| `borrow_record_count` | 加载时计数；借书 ++ | **兼作新 ID 序号** | 清理已还时 --（风险） |
| `payment_next_id` | 加载后 `payment_set_next_id` | 新订单号 ++ | 随进程结束 |

### 2.6 持久化：加载、保存与派生重算

#### 2.6.1 加载顺序（`load_all_data`）

```mermaid
flowchart TD
    L[load_all_data] --> A[1 load_account_data]
    A --> B[2 load_book_data]
    B --> C["3 load_record_data<br/>清零 account/book 派生与 borrow_list<br/>逐条挂 record 并重算"]
    C --> D[4 load_payment_order_data]
```

#### 2.6.2 `load_record_data` 重算规则（核心）

对每条 `BorrowRecord`：

1. **忽略** records 文件中的 fine 字段，用 `calc_fine_from_times(borrow_time, end_time)` 重算（30 天免费，1 元/天）。  
2. **未还**（`is_returned=0`）：`end_time=now` → `account.current_borrow_count++`、`book.borrowed++`（用于展示逾期，非 account.fine）。  
3. **已还**：`account.fine += rec.fine`；不增加 current_borrow_count / borrowed。  
4. **全部**：`account.total_borrow_count++`、`book.borrow_count++`。

**结论：** 写入 `account.txt` / `book.txt` 的计数与 fine **不是持久化真相**；**`records.txt` 才是**。重启后 account/book 派生字段会被 **覆盖重算**。

#### 2.6.3 保存顺序（`save_all_data`）

```mermaid
flowchart LR
    S1[save_account_data] --> S2[save_book_data]
    S2 --> S3[save_record_data]
    S3 --> S4[save_payment_order_data]
```

各步从链表尾沿 `prev` **逆序**写入。保存内容包含派生字段（与 加载时重算形成 **往返语义不一致** 风险，见 DATA-02）。

### 2.7 菜单与功能模块运行逻辑

菜单总览：

```mermaid
flowchart TD
    ROOT[main_menu]
    ROOT --> M1[1 account_menu]
    ROOT --> M2[2 borrow_menu]
    ROOT --> M3[3 admin_operation_menu 需管理员角色]
    ROOT --> M0[0 退出 保存并释堆]
    M3 --> B[book / account_admin / admin_borrow / stats / maintenance]
```

#### 2.7.1 账户模块（`account.c`）

| 功能 | 入口 | 核心逻辑 | 修改的状态 |
|------|------|----------|------------|
| 注册 | `register_account` | 哈希查重 → malloc Account → 挂链/桶 | `account_count++`，写 id |
| 登录 | `login_account` | 用户名+密码匹配 | **`current_user = found`** |
| 登出 | `logout_account` | — | **`current_user = NULL`** |
| 改密 | `update_account_password` | 需已登录 | `current_user->password` |
| 管理员增删改查 | `account_admin_menu` | `account_require_admin()` | 链表/哈希增删改 |

**生命周期 — `current_user`：**

| 阶段 | 值 |
|------|-----|
| 进程启动 | `NULL` |
| 登录成功 | 指向 `account_head` 链中某节点 |
| 登出 | `NULL` |
| 删除所登录账户 | 若命中则置 `NULL` |
| `program_release_heap_memory` | 强制 `NULL`（防 UAF） |

**内置 admin：** 无数据文件时可能创建 `g_builtin_default_account` 堆对象，与文件 admin **可能不是同一指针**（SEC-02 相关）。

#### 2.7.2 图书模块（`book.c`）

| 功能 | 核心函数 | 说明 |
|------|----------|------|
| 检索 | `search_book_by_keyword` | 遍历 `book_head` |
| 列表 | `list_books` | **实现在 `data_stats.c`**（模块边界错位） |
| 管理员增删改查 | `book_menu` | 需 admin；改 `total` 等 |
| 查找 | `find_book_by_isbn` | 哈希桶 O(1) |

#### 2.7.3 借阅模块（`borrow.c` + `record.c`）

**借书调用链：**

```mermaid
flowchart TD
    BB[borrow_book isbn] --> U[account_get_current_user]
    U --> F[find_book_by_isbn]
    F --> V{库存 · 上限 · 未还重复}
    V --> M[malloc BorrowRecord]
    M --> C[create_borrow_record]
    C --> CH[四链 push + 派生 ++]
```

| 步骤 | `create_borrow_record` 变更 |
|------|------------------------------|
| ID | `snprintf(id, "%06d", borrow_record_count++)` |
| 时间 | `borrow_time = time(NULL)` |
| 账户 | `current_borrow_count++`, `total_borrow_count++` |
| 图书 | `borrowed++`, `borrow_count++` |
| 索引 | 全局链 + 哈希 + account/book 子链 |

**还书（`return_book` → `finalize_return_record`）：**

| 字段 | 变更 |
|------|------|
| `is_returned` | → 1 |
| `return_time` | → now |
| `fine` | 按 `FREE_DAYS` / `FINE_PER_DAY` 计算 |
| `account.fine` | += fine |
| `account.current_borrow_count` | -- |
| `book.borrowed` | -- |

**展示：** 未还记录列表用 `borrow_record_display_fine` **实时重算**展示罚金，与 `record.fine` 字段可能不一致（DATA-03）。

#### 2.7.4 支付模块（`payment.c`）

| 阶段 | 行为 |
|------|------|
| 下单 | 快照 `account_id`、`username`、`record_id`（或 `"ALL"` 缴清全部） |
| 待支付 | `PAYMENT_PENDING`；展示剩余时间 |
| 支付成功 | 减少 `account.fine`、相关 `record.fine`；**`save_all_data()`** |
| 过期/取消 | 状态枚举更新 |

订单链表：`payment_order_head`；新单号由 `payment_next_id` 生成，加载后与文件同步。

#### 2.7.5 统计模块（`data_stats.c`）

| 入口 | 功能 |
|------|------|
| `data_stats_reader_menu` | 读者：在借概要、分类、月度热度等四项 |
| `data_stats_menu` | 管理员：Top 借阅、罚金读者、冷门书等 |

只读遍历全局链；**不修改**业务实体（除 `list_books` 展示）。

#### 2.7.6 系统维护（`system_maintenance.c`）

| 功能 | 行为 | 数据影响 |
|------|------|----------|
| 健康检查 | 检查文件存在、计数一致性提示 | 只读 |
| 备份 | 复制四 txt 到 `backup/YYYY-MM-DD_HH-MM-SS/` | 只读源 |
| 清理已还 | `cleanup_returned_records` | **删除**已还 record 四链节点；`borrow_record_count--`（**不**减 total_borrow_count） |
| 改密 | 管理员强制改用户密码 | 写 account 节点 |

### 2.8 核心数据字段完整生命周期

#### 2.8.1 Account 字段

| 字段 | 创建 | 加载 | 借书 | 还书 | 支付 | 保存 | 备注 |
|------|------|------|------|------|------|------|------|
| username/password/id/role/borrow_limit | 注册/读文件 | 读 account.txt | — | — | — | 写回 | 密码明文 |
| current_borrow_count | 0 | **清零后**按未还 record 重算 | ++ | -- | — | 写回 | 派生 |
| total_borrow_count | 0 | 每条 record ++ | ++ | — | — | 写回 | 历史累计 |
| fine | 0 | **清零后**累加已还 record.fine | — | += | 减少 | 写回 | 未还不计入 |

#### 2.8.2 Book 字段

| 字段 | 创建 | 加载 | 借书 | 还书 | 保存 | 备注 |
|------|------|------|------|------|------|------|
| isbn/title/…/total | CRUD/读文件 | 读 book.txt | — | — | 写回 | 事实 |
| borrowed | 0 | 未还 record 重算 | ++ | -- | 写回 | 派生 |
| borrow_count | 0 | 每条 record ++ | ++ | — | 写回 | 历史累计 |

#### 2.8.3 BorrowRecord 字段

| 字段 | 创建 | 加载 | 还书 | 清理 | 保存 | 备注 |
|------|------|------|------|---------|------|------|
| id | `borrow_record_count` 格式化 | 读 records.txt | — | 节点删除 | 写回 | **ID 冲突风险** |
| borrow_time | now | 文件 | — | — | 写回 | |
| return_time / is_returned | 0 / 0 | 文件 | 设置 | — | 写回 | |
| fine | 0 | **重算覆盖** | 公式计算 | — | 写回 | 与展示可能双轨 |
| account* / book* | 借书时绑定 | 重建指针 | — | 释放 | — | 侵入式指针 |

#### 2.8.4 PaymentOrder 字段

| 字段 | 创建 | 加载 | 支付成功 | 保存 |
|------|------|------|----------|------|
| order_id | `payment_next_id++` | 读 payments.txt | — | 写回 |
| 快照字段 | 下单时复制 | 文件 | 不变 | 写回 |
| status | PENDING | 文件 | PAID 等 | 写回 |
| amount | 计算待缴 | 文件 | — | 写回 |

#### 2.8.5 `borrow_record_count` 语义漂移

| 场景 | 值 | 问题 |
|------|-----|------|
| 借书新建 | 作 ID 后 ++ | 与 max(id) 无校验 |
| 清理已还 | -- | max(id) 不变 → **新 ID 可重复**（DATA-01） |

### 2.9 错误处理与会话现状

#### 2.9.1 错误码（`错误码s.h`）

扁平负整数：`ERR_OK(0)` 至 `ERR_BOOK_BORROWED(-14)`。业务函数 `return int`；**但**多处已在 return 前 `common_style_println(ERROR, …)`，无统一「码→文案」层。

| 码 | 宏 | 典型场景 |
|----|-----|----------|
| -1 | ERR_PARAM | 空指针、非法参数 |
| -10 | ERR_NOT_LOGIN | 未登录借书 |
| -11 | ERR_BORROW_LIMIT_REACHED | 达借阅上限 |
| -14 | ERR_BOOK_BORROWED | 重复借同一书 |

完整表见 **§10.4**（原错误码章，随章节顺延后更新）。

#### 2.9.2 权限（旧版）

| role | 值 | 能力 |
|------|-----|------|
| 读者 | 0 | 借还、支付、读者统计 |
| 管理员 | 1 | 全部菜单 + 维护（**无细分**） |

门控函数：`account_require_admin()`。**重构目标**见 **§8 方案 B**。

### 2.10 模块依赖与耦合

```mermaid
flowchart TD
    MAIN[main] --> FIO[file_io]
    MAIN --> ACC[account]
    MAIN --> BK[book]
    MAIN --> BR[borrow]
    MAIN --> DS[data_stats]
    MAIN --> SM[system_maintenance]
    FIO --> PAY[payment]
    PAY -.->|save_all_data| FIO
    COM[common] -.-> ACC
    BR --> DS
    DS --> BR
```

| 耦合类型 | 示例 |
|----------|------|
| 全局状态 | 所有模块读写 `globals.h` |
| 数据冗余 | Account/Book 派生 vs Record |
| 边界错位 | `list_books` 在 stats 不在 book |
| 循环依赖 | file_io ↔ payment |
| UI 混合 | borrow/account 内 printf + return |

### 2.11 已知问题清单（重构需求输入）

| 优先级 | ID | 摘要 |
|--------|-----|------|
| P0 | ARCH-01～04 | 无分层架构、全局状态、四链、派生双轨 |
| P0 | DATA-01～05 | ID 冲突、fine 往返、罚金双视图、支付交叉、清理统计 |
| P1 | LOGIC-01～05 | 错误码语义重叠、权限简化、罚金 DRY |
| P1 | SEC-01～03 | 明文密码、裸指针、txt 解析 |
| P2 | MAINT-01～03 | 注释不一致、线性查找、双轨错误 |

完整描述与触发场景见 [LEGACY-ARCH-001 §10](../02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md#10-问题与漏洞清单)。重构对策见 **§3.2** 对照表及 **§4** 起各需求章。

---

## 3. 总体描述（重构目标版）

> **本章范围：** **重构目标系统**的语境、架构、环境与目录（**需求态，源码尚未实现**）。  
> **现有系统**的架构、运行逻辑、数据生命周期与优缺点见 **§2**。

### 3.1 系统上下文与架构视图（目标）

#### 3.1.1 外部语境与部署

```mermaid
flowchart TB
    subgraph actors [参与者]
        R[读者 角色=0（读者）]
        A[管理员 角色=1（管理员）]
        D[部署者]
    end
    subgraph lms [LMS 控制台进程 Win10/11]
        APP[图书管理程序<br/>表现层/服务层/领域层/数据库层]
    end
    subgraph external [外部系统与文件]
        MY[(MySQL 8.x library_system 主存储)]
        TXT[旧版 txt 四文件 迁移期只读]
        CFG[config/db.ini]
        LOG[runtime/logs/library.log]
        BAK[backup/YYYY-MM-DD_HH-MM-SS/]
    end
    R -->|键盘菜单| APP
    A -->|键盘菜单| APP
    D -->|启停 MySQL| MY
    APP -->|数据库连接 :3306| MY
    APP -.->|迁移读取| TXT
    APP --> CFG
    APP --> LOG
    APP -.-> BAK
```

#### 3.1.2 逻辑分层（进程内）

**依赖方向：** 上层调用下层；**禁止** 表现层 → `mysql.h`。

```mermaid
flowchart TB
    subgraph ui [表现层 ui/]
        U1[菜单 · common · err_present]
    end
    subgraph svc [服务层 service/]
        S1[auth · book · borrow · payment · stats · maintain]
        AZ[authz_service 权限位校验]
        TX[事务 开始/提交/回滚]
    end
    subgraph dom [领域层 domain/]
        P[BR-001~009 罚金/借阅规则]
    end
    subgraph db [数据库层 db/]
        DB[db_account · db_book · db_borrow · db_payment]
    end
    subgraph mysql [MySQL]
        T[(accounts · books · borrow_records · payment_orders)]
    end
    ui -->|返回整型错误码| svc --> dom --> db --> mysql
    svc --> AZ
    svc --> P
```

| 层 | 旧版对应（过渡） | 重构后 |
|----|---------------------|------------|
| ui | main + common + 各 .c printf | 集中 ui/ |
| service | borrow.c / account.c 函数 | 编排 + 事务 + authz_service |
| domain | 分散罚金常量 | policies.c + authz.c |
| db | file_io.c | db/*.c + schema |

#### 3.1.3 借书运行时序列（目标）

```mermaid
sequenceDiagram
    actor U as 读者
    participant UI as 借阅菜单
    participant S as 借阅服务
    participant P as 业务规则
    participant DB as 借阅数据访问
    U->>UI: 输入 ISBN
    UI->>S: borrow_by_isbn
    S->>DB: 查库存/在借
    S->>P: 规则校验
    S->>DB: 开始事务 → 插入 → 提交或回滚
    S-->>UI: LMS_ERR_* 
    UI-->>U: 错误码转用户文案
```

#### 3.1.4 数据关系（MySQL ER）

```mermaid
erDiagram
    accounts ||--o{ borrow_records : account_id
    books ||--o{ borrow_records : book_isbn
    accounts ||--o{ payment_orders : account_id
    borrow_records ||--o| payment_orders : "borrow_record_id 可空"
```

> 派生（不落库）：在借数、可借册数、待缴罚金 — 见 **§5.4**。

#### 3.1.5 功能结构（菜单）

与旧版 **共用**主菜单路径，详见 **§2.7**；重构版须保持选项语义一致。

### 3.2 旧版与重构目标版对照摘要

| 项 | 旧版（§2） | 重构目标版 |
|----|--------------|--------------|
| 架构 | 全局状态 + 多链单体 | 表现层 → 服务层 → 领域层 → 数据库层 |
| 存储 | 4×txt | MySQL |
| 借阅事实源 | records.txt + 四链 | borrow_records 表 |
| 派生字段 | 写 txt 且 加载时重算 | 查询派生，不落库 |
| 持久化 | 加载/保存_all_data | db_init + 事务 |
| 错误码 | 扁平 ERR_* + printf | §10.3 分段码 + 权限位校验 |
| 已知 P0 | §2.11 / LEGACY-ARCH §10 | 各 FR/NFR 闭合 |

### 3.3 功能概览

| 选项 | 名称 | 说明 |
|------|------|------|
| 1 | 登录/账户 | 注册、登录、改密、管理员账户 |
| 2 | 基础借阅 | 借还、记录、搜索、读者统计、支付 |
| 3 | 管理员 | 图书/账户/借阅/统计/维护 |
| 0 | 退出 | 目标：`db_close`（旧版：保存并释堆，§2.3） |

### 3.4 用户特征

| 用户 | 描述 |
|------|------|
| 读者 | 检索、借还、支付罚金 |
| 管理员 | CRUD、报表、维护、迁移 |
| 部署者 | 启停 MySQL、配置 db.ini |

### 3.5 运行环境与约束

| 类别 | 约束 |
|------|------|
| OS | Windows 10/11 x64 |
| DB | MySQL 8.x，`library_system`，utf8mb4 |
| 语言 | C11 为主；可选 C++ 连接封装 |
| 架构 | ui → service → domain → db |
| 网络 | 本机，不依赖外网 |

### 3.6 目标源码目录

与 **§3.1.2** 分层对应；**尚未实现**。

```mermaid
flowchart TB
    ROOT[工程根/]
    ROOT --> CFG[config/ · schema/mysql/]
    ROOT --> SRC[src/main.c · ui/ · service/ · domain/ · db/]
    ROOT --> LEG[legacy/ 过渡期]
    ROOT --> RT[runtime/logs/ · backup/ · docs/]
```

### 3.7 假设与依赖

| 编号 | 描述 |
|------|------|
| ASM-01 | 启动前 MySQL 已运行 |
| ASM-02 | 用户接受控制台交互 |
| DEP-01 | MySQL Connector/C |
| DEP-02 | MinGW gcc |

---

## 4. 具体需求
### 4.1 功能需求总表
| ID | 模块 | 需求描述 | 优先级 | UC |
|----|------|----------|--------|-----|
| FR-001 | 账户 | 读者注册（用户名唯一） | M | UC-001 |
| FR-002 | 账户 | 登录并维持会话 | M | UC-002 |
| FR-003 | 账户 | 未登录禁止借还与受限操作 | M | UC-002 |
| FR-004 | 账户 | 登录用户修改自己的密码 | S | UC-003 |
| FR-005 | 账户 | 管理员列出/修改/删除用户（内置 admin 保护） | M | UC-004 |
| FR-006 | 账户 | 管理员为用户配置 `permissions`（权限位） | S | UC-005 |
| FR-007 | 账户 | 各管理功能按权限位校验（`authz_require`） | M | UC-004 |
| FR-010 | 图书 | 关键字检索书目、展示可借状态 | M | UC-010 |
| FR-011 | 图书 | 管理员新增/修改/删除图书 | M | UC-011 |
| FR-012 | 图书 | 按 ISBN 查看书目详情 | S | UC-012 |
| FR-020 | 借阅 | 读者借阅（库存、上限、未重复借） | M | UC-020 |
| FR-021 | 借阅 | 读者还书并按规则计算罚金 | M | UC-021 |
| FR-022 | 借阅 | 读者查看本人借阅记录 | M | UC-022 |
| FR-023 | 借阅 | 管理员按读者/ISBN/全量/逾期查询 | S | UC-023 |
| FR-030 | 支付 | 读者对罚金创建模拟支付订单 | S | UC-030 |
| FR-031 | 支付 | 模拟确认支付；订单超时标记过期 | S | UC-031 |
| FR-032 | 支付 | 读者/管理员查看订单列表 | S | UC-032 |
| FR-040 | 统计 | 读者菜单内四项概要统计 | S | UC-040 |
| FR-041 | 统计 | 管理员仪表盘、Top 借阅排行 | S | UC-041 |
| FR-050 | 维护 | 数据完整性检查（DB 对账） | S | UC-050 |
| FR-051 | 维护 | 数据库备份（mysqldump 或等价） | C | UC-051 |
| FR-052 | 维护 | 清理已归还历史记录（管理员确认） | C | UC-052 |
| FR-060 | 迁移 | 旧版 txt 导入 MySQL + 对账报告 | M | UC-060 |
| FR-070 | 系统 | 启动连接 DB、执行 schema 检查 | M | UC-070 |
| FR-071 | 系统 | 退出时关闭 DB 连接 | M | UC-071 |

### 4.2 功能需求详述（核心）
#### FR-020 读者借阅图书

| 属性 | 内容 |
|------|------|
| 描述 | 已登录用户输入 ISBN 借书；**事务内**插入 `borrow_records` |
| 前置 | 已登录；图书存在；可借册数>0；未达 `borrow_limit`；无同 ISBN 未还记录 |
| 输入 | `isbn`（≤30 字符） |
| 规则 | BR-003～BR-005 |
| 后置 | 新增一条在借记录 |
| 失败 | 见 §10.5；UC-020 典型：`LMS_ERR_COMMON_NOT_LOGIN` / `LMS_ERR_BOOK_NOT_FOUND` / `LMS_ERR_BORROW_NO_STOCK` / `LMS_ERR_BORROW_LIMIT` / `LMS_ERR_BORROW_ALREADY_ACTIVE` |

#### FR-021 读者归还图书

| 属性 | 内容 |
|------|------|
| 描述 | 对已借记录还书；按 BR-001/002 计算 `fine`；更新 `return_time` |
| 前置 | 已登录；存在对应未还记录 |
| 规则 | 逾期：`ceil(超期天数) * FINE_PER_DAY` |
| 后置 | 记录变为已还；可借册数通过 SQL 自动一致 |

#### FR-006 管理员配置权限位

| 属性 | 内容 |
|------|------|
| 描述 | 具备 `PERM_USER_WRITE` 的管理员为用户设置 `permissions`（及 `role`） |
| 前置 | 操作者已登录；`authz_require(PERM_USER_WRITE)`；目标非内置 admin 或仅超管可改超管 |
| 规则 | BR-011：非超管不得授予自己未拥有的权限位 |
| 输入 | 目标用户 id、`role`（0/1）、`permissions`（勾选或预设模板：编目员/馆务员/超管） |
| 失败 | `LMS_ERR_COMMON_PERMISSION` / `LMS_ERR_ACCOUNT_PERMISSION_ESCALATION` / `LMS_ERR_ACCOUNT_BUILTIN_PROTECTED` |

#### FR-007 管理功能按权限位校验

| 属性 | 内容 |
|------|------|
| 描述 | 所有管理员写操作与敏感读操作经统一 `authz_require(perm)` |
| 实现 | `service/authz_service.c` + `domain/authz.h` 位定义；**禁止**仅在 UI 隐藏菜单而不校验服务层 |
| 映射 | 见 **§8.3** FR→权限位对照表 |

#### FR-060 数据迁移

| 属性 | 内容 |
|------|------|
| 描述 | 自 旧版 txt 导入 MySQL |
| 规则 | account/book 中**派生字段不导入**；records 为借阅事实；孤儿行写入报告跳过 |
| 验收 | 账户数、图书数、在借数与 旧版抽样一致 |

### 4.3 外部接口
#### 4.3.1 用户界面
| 项 | 要求 |
|----|------|
| 形式 | 控制台菜单 + 数字选项 |
| 编码 | UTF-8；中文表格（沿用 common 样式） |
| 惯例 | `[0]` 返回/退出；绿/黄/红提示 |

#### 4.3.2 软件接口
| 接口 | 说明 |
|------|------|
| MySQL | `127.0.0.1:3306`，库 `library_system` |
| C API | Connector/C，**预编译语句** |
| 配置 | `config/db.ini`（不入 git，提供 `db.ini.example`） |

### 4.4 非功能需求
| ID | 类别 | 描述 | 验收 | 优先级 |
|----|------|------|------|--------|
| NFR-001 | 可靠性 | 借、还、支付在事务中完成 | 失败则回滚 | M |
| NFR-002 | 可靠性 | DB 不可用或 库表版本不匹配则拒绝启动 | 退出并提示 | M |
| NFR-003 | 安全 | 密码哈希存储（bcrypt 或等价） | 库中无明文 | M |
| NFR-004 | 安全 | SQL 参数化 | 代码审查 | M |
| NFR-005 | 可维护 | 罚金公式仅在 `policies.c` | 单点实现 | M |
| NFR-006 | 可维护 | 表现层/服务层/数据库层单向依赖 | 表现层不得直连 mysql | M |
| NFR-006a | 安全 | 管理类 FR 须服务层 `authz_require` | 代码审查 + AT | M |
| NFR-007 | 兼容 | Win10 + Win11 实测 | 两版本冒烟 | M |
| NFR-008 | 性能 | 百级数据，单次操作 ≤ 2s | 人工计时 | S |
| NFR-009 | 可观测 | 错误写 `runtime/logs/library.log` | 含模块与 错误码 | S |
| NFR-010 | 数据 | 外键 + 借阅事实表单源 | 库表结构审查 | M |

---

## 5. 数据需求（【重构目标版】）
本章规定 MySQL 表结构与迁移规则；旧版 txt 字段语义见 **§2.5、§2.8** 及 [LEGACY-ARCH-001 §5](../02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md#5-内存数据模型)。

### 5.1 【重构目标版】实体关系（ER）
**状态：** 需求态，**尚未实现**。与 **§3.1.4** 一致，此处复现：

```mermaid
erDiagram
    accounts ||--o{ borrow_records : account_id
    books ||--o{ borrow_records : book_isbn
    accounts ||--o{ payment_orders : account_id
    borrow_records ||--o| payment_orders : "borrow_record_id 可空"
```

### 5.2 设计原则
1. **`borrow_records` 为借阅唯一事实源**  
2. **不持久化** 旧版中 `current_borrow_count`、`borrowed`、`account.fine` 等派生字段  
3. C 侧 结构体 **不含**链表指针；关联用 `account_id` / `book_isbn`  
4. 与旧版 `data.h` 字段长度对齐：username 30、isbn 30、title 100 等  

### 5.3 数据字典（摘要）
#### accounts

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INT | PK, AI | 内部 ID |
| username | VARCHAR(30) | UK, NOT NULL | 登录名 |
| password_hash | VARCHAR(128) | NOT NULL | 密码哈希 |
| role | INT | NOT NULL,默认 0 | 0 读者 1 管理员（**身份**；能否进管理入口） |
| permissions | INT UNSIGNED | NOT NULL,默认 0 | **权限位**掩码；`role=1` 时生效，见 §8.2 |
| is_superuser | TINYINT | NOT NULL,默认 0 | 1=超管，视为拥有全部权限位；内置 admin 须为 1 |
| borrow_limit | INT | NOT NULL,默认 10 | 同时在借上限 |

#### books

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| isbn | VARCHAR(30) | PK | ISBN |
| title | VARCHAR(100) | NOT NULL | 书名 |
| author | VARCHAR(50) | | 作者 |
| publisher | VARCHAR(50) | | 出版社 |
| category | INT | NOT NULL | 见附录 A |
| total_copies | INT | NOT NULL | 馆藏总量 |

#### borrow_records

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INT | PK, AI | 记录 ID |
| account_id | INT | FK | 借阅人 |
| book_isbn | VARCHAR(30) | FK | 图书 |
| borrow_time | BIGINT | NOT NULL | Unix 时间戳 |
| return_time | BIGINT | NULL | NULL=在借 |
| fine | DOUBLE | NOT NULL,默认 0 | 还书时确定 |

#### payment_orders

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| order_no | VARCHAR(30) | UK | 如 P000001 |
| account_id | INT | FK | 账户 |
| borrow_record_id | INT | FK, NULL | NULL 表示缴清全部（legacy `ALL` 语义） |
| amount | DOUBLE | NOT NULL | 金额 |
| method | VARCHAR(20) | | Alipay/WeChat/BankCard |
| status | INT | NOT NULL | 见 §9.2 |
| create_time / expire_time / paid_time | BIGINT | | Unix |

### 5.4 派生数据（仅查询）
| 派生项 | SQL 思路 |
|--------|----------|
| 读者在借数 | `COUNT(*) … WHERE return_time IS NULL` |
| 图书可借册数 | `total_copies − 在借 COUNT` |
| 读者待缴罚金 | 已还且 `fine > 0` 的 SUM，结合支付状态 |

### 5.5 迁移需求（DM）
| ID | 需求 |
|----|------|
| DM-01 | 提供导入工具（C 或 Python 均可） |
| DM-02 | `account.txt`：导入 username、password（导入时 hash）、id、role、borrow_limit；`role=1` 设 `permissions=全位`，内置 admin 设 `is_superuser=1` |
| DM-03 | **不导入** total_borrow_count、fine、current_borrow_count |
| DM-04 | `book.txt`：导入书目与 total；**不导入** borrowed、borrow_count |
| DM-05 | `records.txt`：导入借阅行；关联失败写入 `migration_report` 跳过 |
| DM-06 | 对账：账户数、图书数、在借数与旧版 一致 |

### 5.6 Schema 版本
| version | 说明 |
|---------|------|
| 1 | initial：accounts, books, borrow_records, payment_orders, schema_version |
| 2 | authz：accounts 增加 `permissions`、`is_superuser`（方案 B） |

---

## 6. 业务规则
| ID | 名称 | 规则 | 旧版来源 |
|----|------|------|-------------|
| BR-001 | 免费期 | 借出后 **30** 天内免罚金 | `FREE_DAYS` |
| BR-002 | 逾期罚金 | `ceil(逾期天) × 1.0` 元 | `FINE_PER_DAY` |
| BR-003 | 借阅上限 | 在借数 ≤ `borrow_limit`，默认 10 | account |
| BR-004 | 库存 | 在借数 ≤ `total_copies` | book |
| BR-005 | 不重复借 | 同账户同 ISBN 无未还记录 | borrow |
| BR-006 | 订单过期 | 待支付 **300** 秒后 EXPIRED | `PAYMENT_EXPIRE_SECONDS` |
| BR-007 | 管理入口 | `角色=1（管理员）` 且（`is_superuser=1` 或 `permissions≠0`）方可进入管理员菜单 | account |
| BR-008 | 内置 admin | 系统默认管理员不可删；`is_superuser=1` | account.c |
| BR-009 | 支付方式 | Alipay / WeChat / BankCard | payment.h |
| BR-010 | 操作授权 | 各管理功能执行前须 `authz_require(对应权限位)` | §8.2 |
| BR-011 | 防提权 | 非超管为用户设置的 `permissions` 必须是**操作者权限的子集** | FR-006 |
| BR-012 | 读者能力 | `role=0` 时按代码内 **READER_DEFAULT** 权限包，不依赖 `permissions` 字段 | §8.2 |
| BR-013 | 管理员借还 | 管理员登录后借还/支付走 **READER_DEFAULT**，与旧版一致 | 附录 E |

**实现约束：** BR-001/002 仅在 `policies.c` 实现；禁止在 `file_io`、UI 重复。

---

## 7. 用例规格
### 7.1 用例列表
| UC | 名称 | FR |
|----|------|-----|
| UC-001 | 注册 | FR-001 |
| UC-002 | 登录 | FR-002, FR-003 |
| UC-003 | 改密 | FR-004 |
| UC-004 | 管理用户 | FR-005, FR-006, FR-007 |
| UC-005 | 配置权限位 | FR-006 |
| UC-010～012 | 图书检索/管理/详情 | FR-010～012 |
| UC-020～023 | 借还/query | FR-020～023 |
| UC-030～032 | 支付 | FR-030～032 |
| UC-040～041 | 统计 | FR-040～041 |
| UC-050～052 | 维护 | FR-050～052 |
| UC-060 | 迁移 | FR-060 |
| UC-070～071 | 启停 | FR-070～071 |

### 7.2 UC-020 借阅（详）
| 项 | 内容 |
|----|------|
| 主成功场景 | 输入 ISBN → 服务层校验 BR-003～005 → 开始事务 → 插入记录 → 提交 → 成功提示 |
| 3a | 未登录 | `LMS_ERR_COMMON_NOT_LOGIN` |
| 3b | 无书 | `LMS_ERR_BOOK_NOT_FOUND` |
| 3c | 无库存 | `LMS_ERR_BORROW_NO_STOCK` |
| 3d | 达上限 | `LMS_ERR_BORROW_LIMIT` |
| 3e | 已借未还 | `LMS_ERR_BORROW_ALREADY_ACTIVE` |
| 3f | DB/事务失败 | `LMS_ERR_SYS_DB` / `LMS_ERR_SYS_TX_FAILED` |

---

## 8. 角色与权限（方案 B：身份 + 权限位）

> **本期决策：** 采用 **方案 B**——保留读者/管理员 **身份**（`role`），管理员能力由 **`permissions` 权限位** 细分；完整 RBAC 多表（方案 C）见 OUT-05。

### 8.1 模型说明

**两层判权：**

```mermaid
flowchart TD
    A[用户请求] --> B{已登录?}
    B -->|否| N1[NOT_LOGIN]
    B -->|是| C{role=0 读者?}
    C -->|是| D[READER_DEFAULT 权限包<br/>借还/支付/读者统计]
    C -->|否| E{管理入口?}
    E -->|是| F{is_superuser 或 permissions≠0?}
    F -->|否| N2[PERMISSION]
    F -->|是| G[进入管理员菜单]
    G --> H{具体功能 authz_require 位?}
    H -->|无| N2
    H -->|有| OK[执行业务]
```

| 概念 | 字段/模块 | 作用 |
|------|-----------|------|
| **身份** | `role` | 0=读者，1=管理员；决定能否看到管理入口 |
| **能力** | `permissions` | 管理员子功能开关（位掩码） |
| **超管** | `is_superuser` | 内置 admin；视为全权限，绕过位检查 |
| **读者包** | `domain/authz.h` | `role=0` 时不读库中 `permissions`，用固定默认包 |

**比喻：** 管理员每人一个 **钥匙环**（`permissions`），每扇管理功能门对应一个 **权限位**；超管 master 钥匙开所有门。

### 8.2 权限位定义（`domain/authz.h`）

| 位 | 值（`1u<<n`） | 宏名 | 说明 | 典型 FR |
|:--:|-------------|------|------|---------|
| 0 | 1 | `PERM_BOOK_READ` | 图书查阅 | FR-010, FR-012 |
| 1 | 2 | `PERM_BOOK_WRITE` | 图书增删改 | FR-011 |
| 2 | 4 | `PERM_USER_READ` | 用户列表/详情 | FR-005 |
| 3 | 8 | `PERM_USER_WRITE` | 用户增删改、**配置 permissions** | FR-005, FR-006 |
| 4 | 16 | `PERM_BORROW_ADMIN` | 借阅管理/逾期查询 | FR-023 |
| 5 | 32 | `PERM_STATS_ADMIN` | 管理员统计报表 | FR-041 |
| 6 | 64 | `PERM_MAINTAIN` | 维护/备份/清理/迁移 | FR-050～052, FR-060 |
| 7 | 128 | `PERM_SELF_SERVICE` | 借还、支付、读者统计（读者默认包） | FR-020～032, FR-040 |

**预设模板（管理员 `role=1` 时）：**

| 模板 | permissions 组合 | 适用 |
|------|------------------|------|
| 编目员 | `BOOK_READ \| BOOK_WRITE` | 只维护书目 |
| 馆务员 | `BORROW_ADMIN \| USER_READ` | 借阅 desk |
| 标准管理员 | 除 `MAINTAIN` 外各位 | 日常运营 |
| 超管 | `is_superuser=1`（忽略位） | 内置 admin |

**读者默认包（代码常量）：**

```c
#define READER_DEFAULT  (PERM_BOOK_READ | PERM_SELF_SERVICE)
```

### 8.3 功能需求 → 权限位映射

| FR | 所需权限 |
|----|----------|
| FR-010, FR-012 | `PERM_BOOK_READ` 或 READER_DEFAULT |
| FR-011 | `PERM_BOOK_WRITE` |
| FR-005 列表 | `PERM_USER_READ` |
| FR-005 改/删 | `PERM_USER_WRITE` |
| FR-006 | `PERM_USER_WRITE` + BR-011 |
| FR-020～022, FR-030～032, FR-040 | `PERM_SELF_SERVICE`（读者或管理员借还时） |
| FR-023 | `PERM_BORROW_ADMIN` |
| FR-041 | `PERM_STATS_ADMIN` |
| FR-050～052, FR-060 | `PERM_MAINTAIN` |

**服务层接口（需求级）：**

```c
int authz_require(uint32_t perm);           /* 当前会话是否具备 perm */
int authz_set_permissions(int target_id, uint32_t role, uint32_t perms);
```

### 8.4 角色 × 功能矩阵（摘要）

| 功能 | 未登录 | 读者 | 管理员（须对应权限位） |
|------|:------:|:----:|:----------------------:|
| 注册/登录 | ✓ | — | — |
| 检索图书 | ✗ | ✓ | ✓（`BOOK_READ` 或读者路径） |
| 借还/支付/读者统计 | ✗ | ✓ | ✓（`SELF_SERVICE`；与旧版一致） |
| 改密（本人） | ✗ | ✓ | ✓ |
| 图书增删改 | ✗ | ✗ | 须 `BOOK_WRITE` |
| 用户管理/配权限 | ✗ | ✗ | 须 `USER_READ` / `USER_WRITE` |
| 借阅管理/逾期 | ✗ | ✗ | 须 `BORROW_ADMIN` |
| 管理员全量统计 | ✗ | ✗ | 须 `STATS_ADMIN` |
| 维护/迁移 | ✗ | ✗ | 须 `MAINTAIN` |

**表现层：** 管理员子菜单项按会话权限 **隐藏或禁用**；**仍须在 service 层二次校验**（FR-007 / NFR-006a）。

### 8.5 实现要点（重构目录）

| 层 | 文件 | 职责 |
|----|------|------|
| domain | `authz.h` / `authz.c` | 位常量、`authz_has()`、`READER_DEFAULT` |
| service | `authz_service.c` | `authz_require()`、加载会话 permissions |
| service | 各 `*_service.c` | 业务入口首行调用 `authz_require` |
| db | `db_account.c` | 读写 `permissions`、`is_superuser` |
| ui | `account_admin_menu` | 权限勾选 UI、预设模板 |

---

## 9. 状态与生命周期
### 9.1 借阅记录
| 状态 | 条件 | 允许操作 |
|------|------|----------|
| 在借 | `return_time IS NULL` | 还书 |
| 已还 | `return_time NOT NULL` | 支付罚金（若 fine>0） |

### 9.2 支付订单
| 值 | 名 | 说明 |
|----|-----|------|
| 0 | PENDING | 待支付 |
| 1 | PAID | 已支付 |
| 2 | CANCELLED | 已取消 |
| 3 | EXPIRED | 已过期（BR-006） |

---

## 10. 错误与异常处理
本章规定 重构版的**错误码体系、完整码表、生命周期与功能追溯**，属于 SRS 需求正文。  
设计层展开（分层矩阵、伪代码、实施路线）见 [ERR-LMS-001](../02-设计/ERR-LMS-001-错误码与异常处理规范.md)。  
**当前阶段为前期研讨**：旧版源码仍使用 §10.4 扁平码，尚未按 §10.3 改造。

### 10.1 概述与基本约定
| 项 | 约定 |
|----|------|
| 返回值类型 | 业务函数（服务层及以下）返回 `int` |
| 成功 | `LMS_ERR_OK`（数值 `0`） |
| 失败 | **负整数**；禁止在业务逻辑中使用未定义魔法数字 |
| 用户可见文案 | 由「码 → 中文提示」注册表统一维护（§10.3 第三列），UI 查表呈现 |
| 与 FR 关系 | 每个可失败 FR 须映射到 §10.3 中**最具体**的一枚错误码 |
| 取消操作 | 用户主动取消（如确认框选 n）→ `LMS_ERR_COMMON_CANCELLED`，按提示级处理，非致命错误 |

**重构版须解决的 旧版问题：**

1. 码义重叠（如 `ERR_NOT_FOUND` 与 `ERR_BOOK_NOT_FOUND`）。  
2. 一码多义（如 `ERR_DUPLICATE` 既用于用户名重复，又用于重复借书）。  
3. 服务层既 `printf` 又 `return` 码，界面与调用方信息不一致。  
4. SRS 已要求的 `ERR_DB` / `ERR_TX_FAILED` 在 旧版头文件中缺失。

### 10.2 编码体系（分段负整数）
| 数值区段 | 前缀 | 模块 | 说明 |
|----------|------|------|------|
| `0` | `LMS_ERR_OK` | — | 成功 |
| `-1001`～`-1099` | `LMS_ERR_COMMON_*` | 通用 | 参数、登录、权限、取消等 |
| `-2001`～`-2099` | `LMS_ERR_ACCOUNT_*` | 账户 | 注册、登录、用户管理 |
| `-3001`～`-3099` | `LMS_ERR_BOOK_*` | 图书 | 检索、CRUD |
| `-4001`～`-4099` | `LMS_ERR_BORROW_*` | 借阅 | 借、还、记录查询 |
| `-5001`～`-5099` | `LMS_ERR_PAYMENT_*` | 支付 | 订单、模拟支付 |
| `-9001`～`-9099` | `LMS_ERR_SYS_*` | 系统 | 内存、IO、DB、事务 |

**编码规则（ERR-RQ-01、ERR-RQ-02）：**

- 新增错误只占用所属模块区段内的空闲编号。  
- **一事件一码**；禁止复用已发布码表达不同语义。  
- 服务层→表现层 **只传递整型码**，不传递字符串。

### 10.3 【重构目标版】错误码表（验收基准）
#### 10.3.1 通用段
| 码 | 宏 | 用户提示（中文） | 可恢复 | 写 ERROR 日志 |
|----|-----|------------------|:------:|:-------------:|
| 0 | `LMS_ERR_OK` | — | — | 否 |
| -1001 | `LMS_ERR_COMMON_PARAM` | 输入无效，请检查后重试 | 是 | 否 |
| -1002 | `LMS_ERR_COMMON_NOT_LOGIN` | 请先登录 | 是 | 否 |
| -1003 | `LMS_ERR_COMMON_PERMISSION` | 权限不足 | 是 | 否 |
| -1004 | `LMS_ERR_COMMON_NOT_FOUND` | 未找到相关记录 | 是 | 否 |
| -1005 | `LMS_ERR_COMMON_DUPLICATE` | 记录已存在 | 是 | 否 |
| -1006 | `LMS_ERR_COMMON_CANCELLED` | 已取消 | 是 | 否 |

#### 10.3.2 账户段
| 码 | 宏 | 用户提示 | 典型 FR |
|----|-----|----------|---------|
| -2001 | `LMS_ERR_ACCOUNT_INVALID` | 账户无效 | FR-001, FR-005 |
| -2002 | `LMS_ERR_ACCOUNT_NOT_FOUND` | 账户不存在 | FR-005 |
| -2003 | `LMS_ERR_ACCOUNT_USERNAME_TAKEN` | 用户名已被注册 | FR-001 |
| -2004 | `LMS_ERR_ACCOUNT_BUILTIN_PROTECTED` | 内置管理员不可删除 | FR-005, BR-008 |
| -2005 | `LMS_ERR_ACCOUNT_PERMISSION_ESCALATION` | 不能授予超出您自身权限的范围 | FR-006, BR-011 |

#### 10.3.3 图书段
| 码 | 宏 | 用户提示 | 典型 FR |
|----|-----|----------|---------|
| -3001 | `LMS_ERR_BOOK_NOT_FOUND` | 图书不存在 | FR-010, FR-012, FR-020 |
| -3002 | `LMS_ERR_BOOK_INVALID` | 图书信息无效 | FR-011 |
| -3003 | `LMS_ERR_BOOK_IN_USE` | 该书仍有在借记录，无法删除 | FR-011 |
| -3004 | `LMS_ERR_BOOK_INVALID_TOTAL` | 馆藏册数无效 | FR-011, BR-004 |

#### 10.3.4 借阅段
| 码 | 宏 | 用户提示 | 典型 FR / UC |
|----|-----|----------|--------------|
| -4001 | `LMS_ERR_BORROW_LIMIT` | 借阅已达上限 | FR-020, UC-020 3d |
| -4002 | `LMS_ERR_BORROW_NO_STOCK` | 暂无可借册 | FR-020, UC-020 3c |
| -4003 | `LMS_ERR_BORROW_ALREADY_ACTIVE` | 您已借阅该书且未归还 | FR-020, UC-020 3e |
| -4004 | `LMS_ERR_BORROW_RECORD_NOT_FOUND` | 未找到对应借阅记录 | FR-021, FR-022 |

#### 10.3.5 支付段
| 码 | 宏 | 用户提示 | 典型 FR |
|----|-----|----------|---------|
| -5001 | `LMS_ERR_PAYMENT_NOT_FOUND` | 订单不存在 | FR-030, FR-032 |
| -5002 | `LMS_ERR_PAYMENT_INVALID` | 订单状态不允许此操作 | FR-031, BR-006 |

#### 10.3.6 系统段
| 码 | 宏 | 用户提示 | 典型场景 | 写 ERROR 日志 |
|----|-----|----------|----------|:-------------:|
| -9001 | `LMS_ERR_SYS_MEMORY` | 内存不足 | 分配失败 | 是 |
| -9002 | `LMS_ERR_SYS_IO` | 文件读写失败 | 备份、迁移读写 | 是 |
| -9003 | `LMS_ERR_SYS_DB` | 数据库错误 | 连接/SQL 失败 | 是 |
| -9004 | `LMS_ERR_SYS_TX_FAILED` | 操作未完成，请重试 | 事务回滚 | 是 |

### 10.4 【旧版】错误码与向目标态映射
#### 10.4.1 旧版现状（当前 `错误码s.h`，扁平 `-1`～`-14`）
| 码 | 旧版宏 | 用户提示（示例） | 已知问题 |
|----|-----------|------------------|----------|
| 0 | ERR_OK | — | — |
| -1 | ERR_PARAM | 输入无效 | 过泛 |
| -2 | ERR_NOT_FOUND | 未找到 | 与 -13 重叠 |
| -3 | ERR_BORROWED | 图书有在借 | 与 -14 命名易混 |
| -4 | ERR_INVALID_TOTAL | 册数无效 | — |
| -5 | ERR_PERMISSION | 需要管理员权限 | — |
| -6 | ERR_DUPLICATE | 已存在 | **借书重复误用** |
| -7 | ERR_MEMORY | 内存不足 | — |
| -8 | ERR_INVALID_BOOK | 图书无效 | 与 -13 边界不清 |
| -9 | ERR_INVALID_ACCOUNT | 账户无效 | — |
| -10 | ERR_NOT_LOGIN | 请先登录 | — |
| -11 | ERR_BORROW_LIMIT_REACHED | 借阅已达上限 | — |
| -12 | ERR_BOOK_NOT_ENOUGH | 暂无可借册 | — |
| -13 | ERR_BOOK_NOT_FOUND | 图书不存在 | — |
| -14 | ERR_BOOK_BORROWED | 您已借阅该书 | — |

> 注：SRS 早期条目中的 `ERR_DB`（-15）、`ERR_TX_FAILED`（-16）在旧版头文件中**尚未声明**，重构版统一纳入 §10.3.6 系统段。

#### 10.4.2 旧版 → 目标映射（迁移参照，ERR-RQ-07）
| 旧版宏 | 旧值 | 目标宏 | 目标值 |
|-----------|------|--------|--------|
| ERR_OK | 0 | LMS_ERR_OK | 0 |
| ERR_PARAM | -1 | LMS_ERR_COMMON_PARAM | -1001 |
| ERR_NOT_FOUND | -2 | （按场景拆分，见 §10.3） | — |
| ERR_BORROWED | -3 | LMS_ERR_BOOK_IN_USE | -3003 |
| ERR_INVALID_TOTAL | -4 | LMS_ERR_BOOK_INVALID_TOTAL | -3004 |
| ERR_PERMISSION | -5 | LMS_ERR_COMMON_PERMISSION | -1003 |
| ERR_DUPLICATE | -6 | 注册→`LMS_ERR_ACCOUNT_USERNAME_TAKEN`；借书→`LMS_ERR_BORROW_ALREADY_ACTIVE` | -2003 / -4003 |
| ERR_MEMORY | -7 | LMS_ERR_SYS_MEMORY | -9001 |
| ERR_INVALID_BOOK | -8 | LMS_ERR_BOOK_INVALID | -3002 |
| ERR_INVALID_ACCOUNT | -9 | LMS_ERR_ACCOUNT_INVALID | -2001 |
| ERR_NOT_LOGIN | -10 | LMS_ERR_COMMON_NOT_LOGIN | -1002 |
| ERR_BORROW_LIMIT_REACHED | -11 | LMS_ERR_BORROW_LIMIT | -4001 |
| ERR_BOOK_NOT_ENOUGH | -12 | LMS_ERR_BORROW_NO_STOCK | -4002 |
| ERR_BOOK_NOT_FOUND | -13 | LMS_ERR_BOOK_NOT_FOUND | -3001 |
| ERR_BOOK_BORROWED | -14 | LMS_ERR_BORROW_ALREADY_ACTIVE | -4003 |
| ERR_DB | -15 | LMS_ERR_SYS_DB | -9003 |
| ERR_TX_FAILED | -16 | LMS_ERR_SYS_TX_FAILED | -9004 |

### 10.5 功能需求与错误码追溯
| FR / UC | 场景 | 目标错误码 |
|---------|------|------------|
| FR-001 | 用户名重复 | `LMS_ERR_ACCOUNT_USERNAME_TAKEN` |
| FR-002 / FR-003 | 未登录 | `LMS_ERR_COMMON_NOT_LOGIN` |
| FR-005 | 非管理员/无权限位 | `LMS_ERR_COMMON_PERMISSION` |
| FR-005 | 删内置 admin | `LMS_ERR_ACCOUNT_BUILTIN_PROTECTED` |
| FR-006 | 授予超范围权限 | `LMS_ERR_ACCOUNT_PERMISSION_ESCALATION` |
| FR-007 | 缺权限位 | `LMS_ERR_COMMON_PERMISSION` |
| FR-011 | 删有在借的书 | `LMS_ERR_BOOK_IN_USE` |
| FR-020 | 无书 | `LMS_ERR_BOOK_NOT_FOUND` |
| FR-020 | 无库存 | `LMS_ERR_BORROW_NO_STOCK` |
| FR-020 | 达上限 | `LMS_ERR_BORROW_LIMIT` |
| FR-020 | 重复借 | `LMS_ERR_BORROW_ALREADY_ACTIVE` |
| FR-021 | 无借阅记录 | `LMS_ERR_BORROW_RECORD_NOT_FOUND` |
| FR-030～031 | 订单异常 | `LMS_ERR_PAYMENT_*` |
| FR-070 | DB 不可用 | `LMS_ERR_SYS_DB` |
| UC-020 3f | 事务/DB 失败 | `LMS_ERR_SYS_TX_FAILED` / `LMS_ERR_SYS_DB` |

### 10.6 【重构目标版】错误生命周期（需求）
**状态：** 需求态；旧版无统一生命周期（printf + 扁平 ERR_* 混用，见 §10.4）。

```mermaid
flowchart LR
    A[产生<br/>Domain / DB] --> B[传播<br/>Service 原样返回]
    B --> C[呈现<br/>UI 查表]
    C --> D[日志<br/>SYS 类]
    D --> E[消除<br/>一致状态]
```

| 阶段 | 需求（ERR-RQ） | 说明 |
|------|----------------|------|
| **产生** | ERR-RQ-02 | 各层产生本层最具体码；DB 失败→ SYS 段 |
| **传播** | ERR-RQ-03、06 | 原样向上；事务失败先回滚再返码 |
| **接口对接** | ERR-RQ-03、04 | **仅 UI** 向用户呈现 §10.3 文案；服务层禁止打印业务 ERROR |
| **日志** | ERR-RQ-05、NFR-009 | SYS 段及 §10.3 标注「写日志」者，记录 module + 码名 + 数值 |
| **消除** | — | 可恢复错误数据不变；SYS 错误保留日志供排查 |

### 10.7 错误处理体系需求条目
| 需求 ID | 描述 | 优先级 |
|---------|------|--------|
| ERR-RQ-01 | 采用 §10.2 分段负整数体系 | M |
| ERR-RQ-02 | 一事件一码；禁止一码多义 | M |
| ERR-RQ-03 | 服务层→表现层 只传 `int`；用户文案与 §10.3 码表一致 | M |
| ERR-RQ-04 | 分层职责：UI 呈现、Service 传播、Domain/DB 产生 | M |
| ERR-RQ-05 | SYS 类错误写 `runtime/logs/library.log` | M |
| ERR-RQ-06 | 事务失败则回滚 后返回 `LMS_ERR_SYS_TX_FAILED` | M |
| ERR-RQ-07 | 提供 §10.4.2 旧版映射；迁移期可保留别名宏 | S |
| ERR-RQ-08 | 用户取消→ `LMS_ERR_COMMON_CANCELLED` | S |

### 10.8 异常场景策略
| 场景 | 处理 | 目标错误码 |
|------|------|------------|
| 启动连不上 MySQL | 日志 ERROR，退出，不进入主菜单 | `LMS_ERR_SYS_DB` |
| 事务失败 | 回滚 | `LMS_ERR_SYS_TX_FAILED` |
| 非法输入 | 不访问 DB | `LMS_ERR_COMMON_PARAM` |
| 迁移坏行 | 记录行号，跳过并写入报告 | （迁移报告，非返回码） |
| 未登录操作 | 拒绝 | `LMS_ERR_COMMON_NOT_LOGIN` |
| 权限不足 | 拒绝 | `LMS_ERR_COMMON_PERMISSION` |

### 10.9 与测试文档关系
- 功能验收以 **§10.3 目标码** 为通过准则。  
- [STD-LMS-001](../03-测试/STD-LMS-001-软件测试需求说明书.md) 附录 B 提供 旧版与目标码对照及 AT 抽查项。  
- [ERR-LMS-001](../02-设计/ERR-LMS-001-错误码与异常处理规范.md) 提供分层矩阵与编码阶段实施路线，**不替代本章码表**。

---

## 11. 相关文档与仓库划分
### 11.1 文档体系
工程文档统一置于 **`docs/`**，按生命周期分三层：

```mermaid
flowchart TB
    subgraph main_repo [源码主仓]
        README[docs/README.md]
        REQ[01-需求/<br/>SRS-LMS-001]
        DES[02-设计/<br/>LEGACY-ARCH / ERR-LMS-001]
    end

    subgraph test_repo [独立 Git 仓]
        TEST[03-测试/<br/>STD-LMS-001]
    end

    README --> REQ
    README --> DES
    README -.->|引用| TEST
```

| 文档编号 | 名称 | 路径 | Git 归属 |
|----------|------|------|----------|
| **SRS-LMS-001** | 软件需求规格说明书 | `docs/01-需求/` | 源码主仓（`rewrite`） |
| **STD-LMS-001** | 软件测试需求说明书 | `docs/03-测试/` | **独立 Git 仓库** |
| ADR / SDD | 设计说明（待编） | `docs/02-设计/` | 源码主仓 |

### 11.2 拆分原则
- **01-需求（SRS）**：「做什么」— 功能、数据、规则、错误码。
- **02-设计（SDD/ADR）**：「怎么建」— 模块、接口、Schema（待编写）。
- **03-测试（STD）**：「怎么验」— 用例、环境、通过准则。
- 各层通过 **FR/NFR 编号** 追溯；测试变更不反向修改 SRS。

### 11.3 独立测试仓说明
- `docs/03-测试/` 含独立 `.git`；源码主仓 `.gitignore` 已排除该目录。
- 旧版 txt、运行时数据仍在**项目根目录**，不在 `docs/` 重复存放。

### 11.4 验收原则（摘要）
详细用例与步骤见 **STD-LMS-001**。摘要如下：

- 所有 **M** 级 FR、NFR 须有对应 AT 且通过；
- **Windows 10 与 11** 各完成一轮冒烟；
- 迁移后满足 DM-06 对账要求。

---

## 12. 需求追溯矩阵（RTM）
| FR | UC | BR | 表 | 计划模块 | 测试用例（STD） |
|----|-----|-----|-----|----------|-----------------|
| FR-001 | UC-001 | — | accounts | auth_service, db_account | 见 STD §5 |
| FR-002 | UC-002 | — | accounts | auth_service, session | 见 STD §5 |
| FR-020 | UC-020 | BR-003～005 | borrow_records | borrow_service, db_borrow | AT-020-xx |
| FR-021 | UC-021 | BR-001～002 | borrow_records | borrow_service, policies | AT-021-xx |
| FR-030 | UC-030 | BR-006 | payment_orders | payment_service | AT-030-xx |
| FR-060 | UC-060 | DM | 全表 | migrate 工具 | AT-060-xx |
| FR-070 | UC-070 | — | schema_version | db.c | AT-NFR-002 |

---

## 13. 附录
### 附录 A：图书分类（BookCategory）

| 值 | 名称 |
|----|------|
| 0 | 未分类 |
| 1 | 文学 |
| 2 | 科技 |
| 3 | 历史 |
| 4 | 艺术 |
| 5 | 教育 |
| 6 | 经济 |
| 7 | 其他 |

### 附录 B：`config/db.ini.example`

```ini
[mysql]
host=127.0.0.1
port=3306
user=root
password=请填写本地密码
database=library_system
charset=utf8mb4
```

### 附录 C：【旧版】数据文件

| 文件 | 用途（迁移后仅备份） |
|------|----------------------|
| account.txt | 账户 |
| book.txt | 图书 |
| records.txt | 借阅 |
| payments.txt | 支付 |

### 附录 D：【重构目标版】计划源码目录

同 **§3.6**，见该节 Mermaid 目录图。

### 附录 E：已闭合决策（原 TBD）

| 原 TBD | 决策 |
|--------|------|
| 权限模型 | **方案 B** 权限位（§8）；非完整 RBAC 表 | — |
| 管理员能否借还 | **能**（与旧版 一致）；走 `PERM_SELF_SERVICE` | — |
| 孤儿 record | **跳过 + 迁移报告** |
| 密码算法 | **bcrypt**（迁移时 hash） |
| Win10/11 | **两版本均做冒烟测试** |
| 缴清全部 | `borrow_record_id IS NULL`，旧版等价 `ALL` |

---

## 文档批准

| 角色 | 姓名 | 日期 |
|------|------|------|
| 编制 | 刘昊卓 | 2026-07-29 |
| 审核 | 刘昊卓 | 2026-07-29 |
| 批准 | 刘昊卓 | 2026-07-29 |

---

*本文档为 **测试版** SRS，位于 `docs/01-需求/`。验收见 **STD-LMS-001**（`docs/03-测试/`，独立 Git）。总览见 [docs/README.md](../README.md)。*
