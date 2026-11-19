# ERR-LMS-001 — 错误码与异常处理规范

| 文档属性 | 内容 |
|----------|------|
| **文档编号** | ERR-LMS-001 |
| **名称** | 错误码与异常处理规范 |
| **版本** | 测试版 |
| **需求基线** | [SRS-LMS-001 §9](../01-需求/SRS-LMS-001-软件需求规格说明书.md#9-错误与异常处理)（**码表以 SRS 为准**） |
| **文档性质** | **设计展开稿**（生命周期流程、分层矩阵、实施路线；**不重复 SRS 码表**） |
| **计划实现阶段** | rewrite 编码阶段（见 §5） |

---

## 1. 目的

Legacy 问题与 rewrite 目标见 **SRS §9.1～§9.3**。本文展开 **生命周期、分层职责与编码阶段路线**，码表与 FR 追溯以 SRS 为唯一需求来源。

---

## 2. 生命周期

### 2.1 【重构目标版】总览

> 本节描述 **重构目标版**错误码生命周期；旧版现状为控制台直接打印 + 扁平 `ERR_*`（`-1`～`-14`），见 [SRS §10.4](../01-需求/SRS-LMS-001-软件需求规格说明书.md#104-旧版错误码与向目标态映射)。

```mermaid
flowchart LR
    subgraph origin [产生]
        DB[DB / Domain<br/>产生码]
    end
    subgraph propagate [传播]
        SVC[Service<br/>编排 / 事务<br/>不打印 UI]
    end
    subgraph present [呈现]
        UI[UI<br/>err_present 映射文案<br/>唯一出口]
    end
    subgraph log [日志]
        LOG[runtime/logs/]
    end

    DB -->|return int| SVC
    SVC -->|映射文案| UI
    DB -->|err_log SYS 类| LOG
    SVC -->|err_log SYS 类| LOG
```

### 2.2 产生（Origin）

| 层 | 允许产生 | 禁止 |
|----|----------|------|
| **db/** | 将 Connector/C、SQL 失败映射为 `LMS_ERR_SYS_DB` / `LMS_ERR_SYS_TX_FAILED` | 直接 `printf` |
| **domain/policies** | 业务规则违反 → 对应 `LMS_ERR_BORROW_*` 等 | 访问 UI |
| **service/** | 组合校验；事务失败返回 `SYS_TX_FAILED` | 用户可见文案 |
| **ui/** | **不得**新建业务错误码；仅 `LMS_ERR_COMMON_CANCELLED` | 调用 mysql |

**原则：** 一事件一码；选 **最具体** 的宏（借书重复 → `BORROW_ALREADY_ACTIVE`，不用 `COMMON_DUPLICATE`）。

### 2.3 传播（Propagation）

**伪代码示例（编码阶段实现，当前仅作需求说明）：**

```c
int borrow_service_borrow(const char *isbn) {
    int err = borrow_validate(isbn);
    if (err != LMS_ERR_OK) return err;   /* 原样向上 */
    ...
    if (db_begin() != LMS_ERR_OK) return LMS_ERR_SYS_DB;
    ...
}
```

| 规则 | 说明 |
|------|------|
| 原样返回 | 下层码不随意改写成 `ERR_PARAM` |
| 不吞码 | 禁止 `return ERR_OK` 掩盖失败（用户取消除外） |
| 事务 | 失败必须 ROLLBACK 再返回 `LMS_ERR_SYS_TX_FAILED` |
| 链式 | 可选：日志里记录 `caused_by=%d`，对外仍返回主码 |

### 2.4 接口对接（Presentation）

UI **唯一**负责面向用户的错误呈现。rewrite 阶段计划提供统一呈现接口（名称待定，如 `err_present(code)`），行为要求如下：

| 码类别 | UI 行为 |
|--------|---------|
| `LMS_ERR_OK` | 不提示 |
| `LMS_ERR_COMMON_CANCELLED` | 提示「已取消」（HINT 级） |
| COMMON / ACCOUNT / BOOK / BORROW / PAYMENT | 查表得中文短句 → 控制台 ERROR 级输出 |
| SYS_* | 通用用户文案 + **必须**写日志 |

**禁止：** Service 层 `common_style_println(ERROR, "图书不存在")` 后再 return 码（Legacy 借书即如此 — rewrite 需移除）。

### 2.5 日志（Observability）

| 条件 | 动作 |
|------|------|
| 系统类错误码（SYS 段） | 写 `runtime/logs/library.log`，格式含 `module`、码名、数值、可选 `detail` |
| 用户输入类（PARAM、NOT_LOGIN） | 默认 **不** 写 ERROR 日志，可选 DEBUG |
| 启动失败（DB 不可用） | ERROR + 进程退出 |

日志是否写入由 SRS §9.3「写 ERROR 日志」列及编码阶段映射表定义。

### 2.6 消除（Resolution）

错误被「消除」指调用链结束且用户/系统恢复一致状态：

| 路径 | 消除方式 |
|------|----------|
| 可恢复业务错误 | 用户修正输入后重试；状态未变 |
| 事务失败 | ROLLBACK 后数据与操作前一致 |
| 不可恢复 SYS | 提示退出或联系管理员；日志保留 |
| 取消 | 返回 `OK` 或 `CANCELLED`，菜单继续 |

**验收：** AT-NFR-001（事务失败无脏数据）、NFR-009（日志含 module 与码）。

---

## 3. 分层职责矩阵

| 层次 | 产生 | 传播 | 呈现 | 日志 |
|------|:----:|:----:|:----:|:----:|
| ui/ | | | ✓ | 可选 |
| service/ | ✓ | ✓ | ✗ | 转发 SYS |
| domain/ | ✓ | ✓ | ✗ | ✗ |
| db/ | ✓ | ✓ | ✗ | ✓ |

---

## 4. 与测试的追溯

| 用例 | 期望码 |
|------|--------|
| AT-002-02 未登录借书 | `LMS_ERR_COMMON_NOT_LOGIN` |
| AT-020-02 重复借 | `LMS_ERR_BORROW_ALREADY_ACTIVE` |
| AT-NFR-001 事务失败 | `LMS_ERR_SYS_TX_FAILED`，无脏数据 |
| AT-NFR-002 DB 未启动 | 启动失败 + 日志 |

详见 [STD-LMS-001](../03-测试/STD-LMS-001-软件测试需求说明书.md) 附录 B。

---

## 5. 实施路线（仅规划，当前未编码）

| 阶段 | 内容 | 状态 |
|------|------|------|
| **D0（当前）** | ERR-LMS-001 研讨定稿；SRS §9 同步 | 进行中 |
| **P1** | 更新 `errcodes.h` 分段码表；错误码→文案注册表 | 未开始 |
| **P2** | Service 层去掉业务 ERROR 打印；UI 统一呈现 | 未开始 |
| **P3** | DB 层 SYS 映射；删除 Legacy 别名 | 未开始 |

**说明：** Legacy 源码仍使用 `-1`～`-14` 扁平码；与目标码映射见 **SRS §9.4.2**。

---

## 修订历史

| 版本 | 日期 | 说明 |
|------|------|------|
| 测试版 | 2026-07-29 | 初版：分段码表、生命周期、Legacy 映射 |
