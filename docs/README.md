# 图书管理系统 — 工程文档

本目录存放**非代码**工程制品，按软件生命周期阶段分层（对齐 GB/T 8567、IEEE 29148）。

## 目录结构

```mermaid
flowchart TB
    ROOT[docs/]

    ROOT --> README[README.md<br/>文档体系总览]
    ROOT --> REQ[01-需求/]
    REQ --> SRS[SRS-LMS-001]

    ROOT --> DES[02-设计/]
    DES --> DESR[README.md]
    DES --> LEG[LEGACY-ARCH-001]
    DES --> ERR[ERR-LMS-001]
    DES --> REV[REVIEW-LMS-001]

    ROOT --> TEST[03-测试/<br/>独立 Git 仓]
    TEST --> TESTR[README.md]
    TEST --> STD[STD-LMS-001]
```

## 文档清单

| 阶段 | 目录 | 文档编号 | 名称 | Git 归属 |
|------|------|----------|------|----------|
| 需求 | `01-需求/` | **SRS-LMS-001** | 软件需求规格说明书 | 与源码同仓（`rewrite`） |
| 设计 | `02-设计/` | **LEGACY-ARCH-001** / **ERR-LMS-001** / **REVIEW-LMS-001** / ADR / SDD（待编） | 现状分析、错误码、代码评审与改进路线、架构设计 | 与源码同仓 |
| 测试 | `03-测试/` | **STD-LMS-001** | 软件测试需求说明书 | **`docs/03-测试/` 独立仓** |

## 阅读顺序

1. [SRS-LMS-001 §2](./01-需求/SRS-LMS-001-软件需求规格说明书.md#2-现有系统说明旧版) — **现状：旧版代码怎么跑、优缺点、数据生命周期**
2. [SRS-LMS-001 §3～](./01-需求/SRS-LMS-001-软件需求规格说明书.md) — **需求：重构要做什么**
3. [LEGACY-ARCH-001](./02-设计/LEGACY-ARCH-001-现有代码架构与问题分析.md) — 问题编号与设计侧索引
4. [REVIEW-LMS-001](./02-设计/REVIEW-LMS-001-代码现状评审与改进报告.md) — **代码评审：实测缺陷、定级与改进路线（含可复现实验）**
5. [STD-LMS-001](./03-测试/STD-LMS-001-软件测试需求说明书.md) — **怎么验**

## 仓库与忽略规则

| 路径 | 说明 |
|------|------|
| `docs/01-需求/`、`docs/02-设计/`、`docs/README.md` | 纳入**源码主仓**提交 |
| `docs/03-测试/` | **独立 Git**；源码主仓 `.gitignore` 已排除，避免嵌套冲突 |

测试数据（legacy txt、备份）仍在项目根目录，由源码仓管理，不在 `docs/` 重复存放。

| 路径 | 说明 |
|------|------|
| `account.txt` 等四文件 | 运行时主数据（项目根目录） |
| `backup/YYYY-MM-DD_HH-MM-SS/` | 程序备份快照（ISO 时间戳子目录） |

## 源码根目录：工具与缓存（非文档）

与 `docs/` 并列、属于**源码工程**的目录，不要与工程文档混淆：

| 路径 | 性质 | Git | 说明 |
|------|------|-----|------|
| `.vscode/` | IDE **配置** | **提交** | 编译任务、调试、IntelliSense（团队共享） |
| `.vs/` | Visual Studio **缓存** | **忽略** | ipch、Browse.VC.db 等；已删除，打开 VS 会重建 |
| `.cache/` | clangd 等 **缓存** | **忽略** | 语言服务索引；已删除，可自动重建 |
| `main.exe` | **编译产物** | **忽略** | 由 `.vscode/tasks.json` 生成 |

详见根目录 [`.gitignore`](../.gitignore)。
