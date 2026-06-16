MiniOB 向量类型数据存储实验指导书

数据库系统设计实践课程

适用环境：Windows + WSL2 + Docker + MiniOB


# 向量数据库简介

向量数据库是专门用于高维向量数据存储、索引与高效检索的新型数据库系统，已成为人工智能时代的核心基础设施。其诞生源于全球 80% 以上非结构化数据（文本、图像、音频、视频等）的爆炸式增长，以及大语言模型对外部长期记忆与事实依据的迫切需求。传统关系型数据库无法直接处理非结构化数据，基于关键词的搜索仅能实现字面匹配，而暴力精确 kNN 检索在亿级高维数据场景下存在极高延迟。向量数据库有效解决了上述问题，同时为大语言模型提供外部知识库，显著缓解 "幻觉" 现象。

向量数据库的核心原理是通过预训练 AI 模型将非结构化数据映射为固定维度的稠密向量，利用欧氏距离、余弦相似度、内积等度量方式计算向量间的语义相似度，从而实现语义检索。为克服 "维度灾难"，向量数据库普遍采用近似最近邻（ANN）索引技术，通过牺牲极小的召回率换取毫秒级查询响应，工业界主流实现包括 IVF 系列、HNSW 等。

目前主流向量数据库产品分为三类：原生向量数据库（如 Milvus）、传统数据库向量扩展（如 pgvector）以及云厂商托管向量服务，广泛应用于检索增强生成（RAG）、语义搜索、推荐系统等场景。本课程实验基于 MiniOB 关系型数据库内核，实现向量数据类型支持、相似度计算算法与 IVF_Flat 近似索引，帮助学生掌握向量检索的核心技术原理与工程实现方法。


# 目录

第 1 章  实验概述与任务范围

第 2 章  实验环境与项目准备

第 3 章  A1 实现向量类型数据的存储

3.1  需求分析

3.2  源码定位与设计思路

3.3  实现步骤指导

3.4  编译运行与功能验证

3.5  常见问题与处理方法

3.6  本任务小结

第 4 章  A2 实现向量类型数据的距离计算

4.1  需求分析

4.2  源码定位与设计思路

4.3  实现步骤指导

4.4  编译运行与功能验证

4.5  常见问题与处理方法

4.6  本任务小结

第 5 章  A3 实现向量距离精确查询与排序

5.1  需求分析

5.2  源码定位与设计思路

5.3  实现步骤指导

5.4  编译运行与功能验证

5.5  常见问题与处理方法

5.6  本任务小结

第 6 章  A4 实现 IVF_Flat 索引进行近似向量距离搜索

6.1  需求分析

6.2  源码定位与设计思路

6.3  实现步骤指导

6.4  编译运行与功能验证

6.5  常见问题与处理方法

6.6  本任务小结


附录 A  命令速查与截图清单





# 第 1 章  实验概述与任务范围

## 1.1实验简介

在人工智能、大模型应用、多模态检索、推荐系统等技术快速发展的当下，高维向量数据已成为承载文本、图像、音频、语义特征等信息的核心载体，向量数据库凭借对高维向量的存储、管理、相似度计算与高效检索能力，成为 AI 基础设施的关键组成部分。MiniOB 作为 OceanBase 开源的轻量级教学级关系型数据库，原生仅支持整型、浮点型、字符串等基础标量数据类型，不具备向量数据的存储、计算与检索能力，无法满足向量相似度查询、近似搜索等核心需求。

本实验以 MiniOB 数据库为开发平台，聚焦向量类型数据存储与检索核心技术，对 MiniOB 进行系统性功能扩展，从零实现向量数据类型的完整生命周期管理。实验覆盖向量数据从磁盘存储、内存管理、语法解析、距离计算，到精确相似度查询、结果排序，再到IVF_Flat 近似最近邻搜索索引的全流程功能，填补 MiniOB 在向量数据处理上的空白。

## 1.2实验目标

实验旨在通过工程化项目实践，帮助学生系统掌握关系型数据库向向量数据库扩展的完整技术体系，深入理解数据库内核与向量检索算法的融合机制。通过真实数据库内核开发实践，学生将深入理解关系型数据库扩展非标量数据类型的底层机制，掌握向量存储格式设计、常用向量距离算法（欧氏距离、余弦距离、内积）的实现逻辑、向量距离精确查询与排序执行流程，同时掌握工业界主流的 IVF_Flat 向量索引原理与实现方法。

实验以工程实践为核心，将数据库原理、存储引擎技术、执行引擎架构与向量检索算法深度融合，使学生具备独立为传统关系型数据库扩展向量检索功能的工程能力，能够从零开始构建基础向量检索系统，为后续学习更复杂的向量索引技术与分布式向量数据库奠定坚实基础。

## 1.3 实验任务描述

实验基于 MiniOB 数据库系统，旨在实现一套完整的向量数据库核心功能。分为四个递进的阶段，从底层的向量数据存储与计算，逐步演进至上层的高性能近似检索与查询优化。

任务一 A1 实现向量类型数据的存储


任务二 A2 实现向量类型数据的距离计算


任务三 A3 实现向量距离精确查询与排序


任务四 A4 实现 IVF_Flat 索引进行近似向量距离搜索


# 第 2 章  实验环境与项目准备

## 2.1 推荐环境

推荐使用 Windows + WSL2 Ubuntu-24.04 + Docker Desktop + MiniOB 的组合。源码放在 WSL 的 Linux 文件系统中，Docker 容器负责统一编译与运行，IDE 负责阅读和编辑项目。


## 2.2 WSL 与 Docker 检查

若本机尚未安装 WSL 发行版，可在管理员 PowerShell 中安装 Ubuntu-24.04。若需要将发行版数据放到非 C 盘，可通过 --location 指定安装路径。

进入 Ubuntu 后，建议先确认当前路径、磁盘空间以及 Docker 是否可用。

## 2.3 课程环境包与 MiniOB 源码准备

将课程环境包复制到 WSL 工作目录。假设环境包位于 Windows 的 E:\1\MiniOB课程环境包.tar.gz，则在 Ubuntu 中对应路径为 /mnt/e/1/MiniOB课程环境包.tar.gz。实际使用时应根据自己的文件位置修改路径。



图 2-1  MiniOB 环境包导入和压缩示例

解压后通常可以看到 miniob-course.tar.gz、course_env 目录以及环境安装说明文档。其中 miniob-course.tar.gz 是 Docker 镜像包，应使用 docker load 导入，不要继续当作普通压缩包解压。

MiniOB 源码建议放在 WSL 的 Linux 文件系统中，避免放在 /mnt/c 等 Windows 挂载目录下编译。若 GitHub 访问不稳定，可在网络稳定后重试，或临时使用可用的 GitHub 代理镜像。（这里给一个镜像git clone https://gh.llkk.cc/https://github.com/oceanbase/miniob.git miniob）


git -C miniob submodule update --init --recursive这一步由于网络不稳定一直卡住，推荐使用这个镜像 git -C miniob submodule update --init --recursive。



图 2-2  MiniOB 源码拉取过程示例

## 2.4 启动课程 Docker 容器并验证原始环境

进入容器后，默认项目路径为 /workspace/miniob。可以通过 pwd 和 ls 检查是否能看到 build.sh、CMakeLists.txt、src、test 等文件。

看到 miniob > 提示符后，可先执行普通建表、插入和查询语句，确认原始 MiniOB 环境已经跑通。

## 2.5 修改代码

本实验可使用 VS Code 修改源码。在 WSL 终端中进入 MiniOB 源码目录，并打开项目：

打开后，在 VS Code 左侧文件栏中找到需要修改的源码文件，直接编辑并保存即可。代码修改完成后，回到 Docker 容器终端中重新编译，编译成功后运行MiniOB：

看到 miniob > 后输入 SQL 语句验证修改效果。

# 第 3 章  A1 实现向量类型数据的存储

## 3.1 需求分析

VECTOR 类型字段的定义格式为 ATTR_NAME VECTOR(N)。其中 ATTR_NAME 为字段名，VECTOR 为字段类型，N 表示该向量包含 N 个单精度浮点数。若只写 VECTOR 而不带括号，则使用默认维度 2048；最大维度为 16383；VECTOR() 空括号应报错。

从实现角度看，VECTOR 类型不是普通字符串字段。系统需要在字段定义阶段记录向量长度，在插入阶段将字符串形式的向量转换为连续 float 数组，并在插入和比较时进行类型与维度校验。

## 3.2 源码定位与设计思路

在开始编码前，应先梳理 SQL 从解析到执行的链路。表 3-1 列出 A1 任务需要重点关注的模块。


## 3.3 实现步骤指导

### 3.3.1 支持 VECTOR 字段建表

第一步应先让 SQL 解析器能够识别 VECTOR 和 VECTOR(N)。语法上需要区分三种情况：不带括号表示默认维度，带数字括号表示指定维度，空括号表示非法。


实现时建议在解析结构中统一维护默认维度、最大维度和单个 float 字节数。建表执行阶段还应二次校验字段长度，避免仅依赖语法规则。

### 3.3.2 支持 STRING_TO_VECTOR 插入

完成建表后，需要支持把字符串形式的向量转换成内部二进制格式。STRING_TO_VECTOR 的参数格式应为被方括号包围的逗号分隔数字列表，例如 [1,2,3]、[1.5,-2,3.25]。


实现时可在向量类型模块中提供字符串到 float 数组的转换逻辑，在 Value 中保存连续二进制 float 数据。插入语句生成阶段应检查字段类型为 VECTOR 时，传入值必须是 VECTOR 类型，并且 value.length() 必须与 field.len() 一致。

### 3.3.3 补充 VECTOR 比较规则

课程要求 VECTOR 不能与其他类型比较，可以与其他 VECTOR 做等值比较，但不支持其他比较操作。因此需要在表达式类型检查或比较执行阶段拦截非法操作。


若 SELECT * 暂时无法把 VECTOR 字段友好显示为字符串，只要查询执行逻辑正确、非法比较能失败即可。展示输出可以在后续扩展 VECTOR_TO_STRING 时优化。

## 3.4 编译运行与功能验证

步骤：

第一步：编译

第二步：运行 observer

第三步：建表验证

第四步：插入验证

第五步：比较规则验证

## 3.5 常见问题与处理方法


## 3.6 本任务小结

本任务完成了 MiniOB 中 VECTOR 类型数据存储的核心链路扩展：SQL 解析阶段识别 VECTOR 字段，建表阶段保存向量字段长度，插入阶段通过 STRING_TO_VECTOR 将字符串转换为连续 float 二进制数据，并在字段类型、维度、比较操作等方面进行校验。

通过本任务可以进一步理解数据库系统中新数据类型的支持并不是单点修改，而是贯穿 SQL Parser、语义分析、元数据管理、运行时 Value、记录写入和表达式执行等多个模块。后续若继续完成距离计算和排序查询，可在当前 VECTOR 存储能力的基础上扩展 DISTANCE、VECTOR_TO_STRING、ORDER BY、LIMIT 以及向量索引等功能。

# 第 4 章  A2 实现向量类型数据的距离计算

## 4.1需求分析

本次需求旨在为数据库系统扩展向量数据类型专用 SQL 函数，实现向量与字符串的双向转换、向量间距离计算核心能力，完善 VECTOR 类型的业务使用场景，满足向量数据的运算、格式化展示与查询匹配需求。函数体系包含三类核心功能：向量字符串互转函数、通用向量距离计算函数，所有函数均围绕 VECTOR 数据类型设计，具备严格的参数校验、格式规范与错误处理机制。

字符串转向量函数：STRING_TO_VECTOR (string)

将符合规范格式的字符串转换为 VECTOR 类型的二进制向量，是向量数据的输入入口。要求输入字符串为方括号包裹、逗号分隔的浮点数列表，支持自动忽略空白字符；参数为字符串类型，必须使用引号包裹，格式解析失败时抛出异常。

向量转字符串函数：VECTOR_TO_STRING (vector)

作为 STRING_TO_VECTOR 的逆操作，接收 VECTOR 类型的二进制数据，输出标准格式的字符串表示，用于向量数据的展示与序列化，参数非合法向量值时触发错误。

通用距离计算函数：DISTANCE (vector, vector, string)

用于计算两个向量之间的相似度 / 距离，支持三种标准化算法。前两个参数为 VECTOR 类型数据（可来自数据表字段或查询构造向量），第三个参数为带引号的字符串类型算法标识，支持COSINE（余弦距离）、DOT（内积）、**EUCLIDEAN（欧式距离）** 三种取值，同时兼容 l2_distance（欧式距离别名）、cosine_distance、inner_product 等专用语法。

关键规则与约束方面，本功能体系对格式、参数、错误处理及兼容性均作出了明确规范。向量字符串统一采用 [数值1, 数值2, ...]的格式，系统会自动修剪其中的所有空白字符，确保解析过程不受无关空格干扰；所有字符串类型参数必须使用引号包裹，而向量参数则支持数据表字段引用与通过STRING_TO_VECTOR动态构造两种形式，兼顾了数据查询的灵活性与直接性。系统具备完善的错误处理机制，当遇到非法格式的向量字符串、非向量类型的参数或不支持的距离算法类型时，均会抛出明确的错误提示，帮助用户快速定位并修正问题。同时，为满足复杂查询场景的需求，所有函数均支持嵌套调用，用户可在 SQL 语句中自由组合使用，实现向量数据的转换与运算一体化处理。

应用场景则支持在 SQL 查询中直接完成向量构造、格式转换、距离计算，可用于向量相似度检索、数据格式化输出、向量运算分析等场景，大幅提升 VECTOR 数据类型的实用性与易用性。

## 4.2 源码定位与设计思路

在开始编码前，应先梳理 MiniOB 的执行链路。表 2-1 列出 A2 任务需要重点关注的模块。

本任务基于MiniOB框架实现向量转换与向量距离计算自定义函数。通过复用系统原生向量存储与解析能力，结合Value通用数据结构，支撑向量、浮点、字符串数据的流转存储。核心通过扩展表达式系统，新增函数表达式类型，实现向量互转和三种向量距离计算逻辑。同时修改词法语法解析规则，让数据库识别自定义函数语法并生成对应表达式节点。新增函数表达式绑定逻辑，校验参数合法性，保证表达式可用。最后复用原生计划生成与执行机制，兼容新增函数，无需改动算子即可正常执行，完整实现任务功能。

## 4.3 实现步骤指导

### 4.3.1 支持 STRING_TO_VECTOR(string)

3.3.2已实现

### 4.3.2 支持VECTOR_TO_STRING(vector)

给定一个 VECTOR 列值的二进制表示，此函数返回其字符串表示，该格式与 STRING_TO_VECTOR() 函数的参数格式相同。无法解析为向量值的参数会引发错误。


VECTOR_TO_STRING 函数用于将数据表中二进制存储的向量类型数据，还原为与 STRING_TO_VECTOR 入参格式一致的标准向量字符串，实现向量格式双向转换。函数具备参数合法性校验能力，针对非法、异常的向量数据可主动抛出错误。经测试，该函数支持全表查询、条件范围查询下的正常向量转换，可稳定解析合法向量数据；若向量数据超出合法边界、存在异常，函数执行失败，实现了向量数据合法性校验与格式转换的核心功能。

### 4.3.3 实现DISTANCE(vector, vector, string)

计算两个向量之间的距离，根据指定的计算方法。它接受以下参数：

第一个参数：数据表中 VECTOR 类型字段

第二个参数：查询输入的 VECTOR 类型向量

第三个参数：距离算法类型（字符串格式，必须加引号）

支持值：COSINE（余弦距离）、DOT（内积）、EUCLIDEAN（欧氏距离）


DISTANCE 函数用于按照指定算法计算两个向量的距离，支持 EUCLIDEAN 欧氏距离、COSINE 余弦距离、DOT 内积三种计算方式。函数接收数据表向量字段、自定义输入向量、算法名称字符串三个参数，且算法名称必须使用引号包裹，同时要求前后向量维度、类型合法统一。测试结果表明，函数对大小写合法算法标识、合规向量参数均可正常计算执行；但在参数类型不匹配、向量来源不符合规范、算法名称未加引号等非法场景下会执行失败，具备完善的参数合法性校验能力，能够准确区分合法与非法调用场景，完整实现了多策略向量距离计算与参数校验功能。

## 4.4 编译运行与功能验证

步骤：

第一步：建表验证

第二步：插入验证

第三步：VECTOR_TO_STRING(vector)验证

第四步： DISTANCE()验证

## 4.5 常见问题与处理方法


## 4.6 本任务小结

本次任务基于MiniOB框架完成向量处理自定义函数的开发，主要实现VECTOR_TO_STRING向量格式转换函数与DISTANCE向量距离计算函数。功能开发依托系统原有向量存储与解析能力，拓展表达式体系新增自定义函数表达式，适配对应的词法与语法解析规则，并完善表达式绑定校验逻辑，实现了合规SQL语句的正常解析与执行。其中，VECTOR_TO_STRING能够将二进制向量数据还原为标准字符串格式，与STRING_TO_VECTOR实现双向格式转换，并对非法向量数据进行报错拦截；DISTANCE函数支持欧氏距离、内积、余弦距离三种向量运算方式，严格校验参数类型、向量维度及算法格式合法性，可区分合法调用与不规范调用场景。

# 第 5 章  A3 实现向量距离精确查询与排序

## 5.1 需求分析

本任务要求MiniOB支持通过SELECT语句查询给定查询向量与表中存储向量之间的距离，示例如下：

SELECT id,
       DISTANCE(vector, STRING_TO_VECTOR("[1.01231,2.0123123,3.0123123,4.01231231]"), "COSINE")
FROM vector_table;

其中vector为vector_table中的向量字段名，STRING_TO_VECTOR用于将字符串形式的查询向量转换为VECTOR类型。执行查询时，需要检查表中向量字段与查询向量的维度是否一致；若维度不同，应返回错误或FAILURE。

同时，任务要求MiniOB支持通过AS为查询列指定别名，并支持通过ORDER BY对查询结果排序。ORDER BY的排序对象可以是普通字段、DISTANCE函数结果，也可以是SELECT列表中指定的别名。

SELECT id, vector,
       DISTANCE(vector, STRING_TO_VECTOR("[1.01231,2.0123123,3.0123123,4.01231231]"), "COSINE") AS dis
FROM vector_table
ORDER BY dis;

从实现角度看，本任务不是单独增加一个SQL函数，而是需要贯通函数表达式解析、表达式绑定、SELECT语句结构、逻辑计划生成、物理排序执行和结果列名输出等多个环节。

## 5.2 源码定位与设计思路

在开始编码前，应先梳理 MiniOB 的 SELECT 执行链路。表 3-1 列出 A3 任务需要重点关注的模块。


整体设计思路是：解析阶段识别函数表达式、AS别名和ORDER BY子句；绑定阶段将字段名和函数参数解析为可执行表达式；逻辑计划阶段在Project节点下方挂接Sort节点；物理执行阶段先物化子算子输出，再计算ORDER BY表达式对应的排序键，最后按升序输出结果。

对于任务二尚未完成的情况，本任务只需要补齐任务三必要的最小函数能力，即 VECTOR_TO_STRING和DISTANCE。STRING_TO_VECTOR已由任务一实现，可直接复用。

## 5.3 实现步骤指导

5.3.1 补齐任务三必要的向量函数

第一步应先确认现有代码是否已经支持VECTOR_TO_STRING和DISTANCE。如果只存在 STRING_TO_VECTOR，则需要为任务三补齐最小函数前置能力。VECTOR_TO_STRING 用于将 VECTOR 值转换为字符串显示，DISTANCE用于计算两个VECTOR值之间的距离。


实现时应将函数作为表达式系统的一部分处理，而不是只在 INSERT 中特殊处理。函数表达式需要能够保存函数名和参数列表，并在执行时逐个求出参数值。

DISTANCE 的第三个参数为字符串，支持值包括COSINE、DOT、EUCLIDEAN，也可根据实现兼容 l2_distance、inner_product、cosine_distance等名称。若传入未知距离算法，应返回错误。

5.3.2 支持距离查询和维度检查

第二步应支持在SELECT查询列表中直接调用DISTANCE。执行DISTANCE时，需要从当前行中读取表字段向量，再读取用户输入的查询向量，并在计算前检查两个向量长度是否一致。由于每个元素是单精度浮点数，二进制长度一致即可表示维度一致。


维度检查不能只依赖建表和插入阶段。查询向量由用户在 SQL 中临时给出，因此 DISTANCE 函数执行阶段仍必须再次检查维度，防止二进制长度不一致的向量参与计算。

5.3.3 支持 AS 别名

第三步应支持通过 AS 为 SELECT 查询列指定别名。别名不仅影响最终输出表头，还需要支持在 ORDER BY 子句中被引用。


实现时需要注意，字段表达式在绑定过程中可能会重新设置名称。若语法解析阶段已经通过AS指定了别名，绑定阶段应保留该别名；若没有别名，则使用原始字段名或表达式文本作为输出列名。

5.3.4 支持 ORDER BY 排序

第四步应实现ORDER BY子句。ORDER BY需要支持普通字段、函数表达式以及SELECT列别名。对于本任务，可以采用内存排序方式：先读取子算子全部输出并物化为临时行，再计算每一行的排序键，最后按排序键升序输出。


逻辑计划生成时，应将排序算子插入到Project算子下方。这样排序阶段可以访问原始字段和函数表达式，Project阶段则负责最终输出列的选择和列名显示。

需要特别注意算子生命周期。若排序逻辑算子使用局部unique_ptr创建后仅保存指针地址，函数作用域结束后可能触发stack-use-after-scope。正确做法是将SortLogicalOperator作为上层算子的子节点，由unique_ptr正确转移所有权。

5.3.5 保存代码并生成压缩包

功能验证通过后，应提交Git版本并生成源码压缩包。建议使用git archive从当前提交生成 tar.gz，这样可以避免把build_debug、build、临时日志和旧压缩包一并打进去。


## 5.4 编译运行与功能验证

步骤：

第一步：向量函数验证

第二步：距离精确查询验证

第三步： AS别名与ORDER BY排序验证

第四步： 维度不一致验证

## 5.5 常见问题与处理方法


## 5.6 本任务小结

本任务完成了MiniOB中向量距离精确查询与排序的核心功能扩展。通过补齐任务三所需的VECTOR_TO_STRING与DISTANCE函数，系统能够将VECTOR字段转换为字符串输出，并支持欧氏距离、内积和余弦距离等距离计算。

在查询能力方面，本任务支持在SELECT语句中计算表中向量字段与查询向量之间的距离，支持AS为普通字段和函数结果指定别名，支持ORDER BY按普通字段、函数结果或别名进行升序排序，并在距离计算时完成维度一致性检查。

通过本任务可以进一步理解数据库中新 SQL 能力的实现并不是单点修改，而是需要同时调整 Parser、表达式系统、语义绑定、逻辑计划、物理计划和执行算子等多个模块。后续若继续完成选做题，可在当前精确查询和排序能力基础上扩展LIMIT、IVF_Flat索引和近似向量搜索。

# 第 6 章  A4 实现 IVF_Flat 索引进行近似向量距离搜索

## 6.1 需求分析

本任务旨在将 MiniOB 从“精确全表扫描”提升至“基于 IVF_Flat 索引的近似最近邻搜索（ANN）”，以应对大规模向量数据的高效查询需求。

功能需求：

索引创建：支持 CREATE VECTOR INDEX 语法，需解析并存储 ivfflat 类型的索引参数（lists, probes），以及对应的距离计算度量（l2_distance, cosine_distance, inner_product）。

物理算子优化：当查询包含 ORDER BY 且排序对象为 DISTANCE 函数，且表中对应列存在 IVF_Flat 索引时，优化器应自动选择 VECTOR_INDEX_SCAN 物理算子，通过索引扫描而非全表扫描来获取候选结果。

排序与限制：完善 LIMIT 算子的实现，确保在向量近似检索中能够结合 ORDER BY 正确返回 Top-K 结果。

## 6.2 源码定位与设计思路

以下是完成实验四需要重点关注的代码文件，部分不在本来目录中的文件需要自己创建并实现。


## 6.3 实现步骤指导

### 6.3.1 向量距离度量函数与截断支持

本步骤实现结果集限制功能。通过在逻辑计划生成阶段将 LIMIT 参数注入到 Project 或 Sort 算子中，确保物理执行层能够利用 LimitPhysicalOperator 维护记录计数，从而在获取足够的 Top-K 个最近邻后，立即终止下层算子的递归迭代，避免无效的计算开销。

实现关键点：在 expression.cpp 的 FunctionExpr::calc_function 中实现 L2、Inner Product、Cosine 三种距离逻辑；在 ProjectLogicalOperator 与 SortLogicalOperator 中正确透传 LIMIT 属性，并由 LimitPhysicalOperator 在执行阶段进行计数截断。

### 6.3.2 创建 IVF_Flat 索引

本步骤实现对指定向量列构建 IVF_Flat 索引的语法解析与执行。IVF (Inverted File) 索引通过 K-Means 聚类将向量空间划分为 lists 个 Voronoi 单元。实现时，需在 CreateIndexExecutor 中完成索引的初始化逻辑，即调用 IvfflatIndex::create 触发聚类训练。参数 probes 决定了近似搜索时的探查范围，其在索引元数据中必须被正确记录。通过 WITH 子句支持参数自定义。


实现关键点：在 yacc_sql.y 中扩展索引创建语法，支持 WITH 子句及其 KV 键值对解析；在 CreateIndexExecutor 中校验参数有效性并触发 IvfflatIndex::create 进行 K-Means 聚类训练。

### 6.3.3 执行 IVF_Flat 近似搜索

本步骤验证优化器能否识别向量索引，并执行 ann_search 进行近似 Top-K 检索。实现时，通过修改 PhysicalPlanGenerator，优化器得以在执行计划构建阶段“感知”到 IvfflatIndex 的存在。当查询涉及 ORDER BY DISTANCE 时，优化器主动放弃原有的全表扫描（TableScan），转而选择下压 VectorIndexScan 算子。该算子通过 ann_search 方法查询聚类中心，仅在选定的 probes 个最近簇中进行检索。


实现关键点：在 PhysicalPlanGenerator 中植入探测逻辑，通过 dynamic_cast 识别表中的 IvfflatIndex，将全表扫描算子替换为 VectorIndexScanPhysicalOperator；确保算子内部调用 ann_search 并正确传递 probes 参数以调整检索精度。

## 6.4 编译运行与功能验证

步骤：

第一步：建表验证LIMIT

第二步： 创建IVF_Flat向量索引

第三步： 使用 IVF_Flat 索引进行查询

## 6.5 常见问题与处理方法

## 6.6 本任务小结

本任务成功在 MiniOB 中构建了基于 IVF_Flat 索引的向量近似最近邻搜索 (ANN) 能力，标志着系统从精确查询迈向了高性能近似检索阶段。

在功能扩展方面，本任务完成了从向量索引定义到执行的全链路支持：支持 CREATE VECTOR INDEX 语法及 lists、probes 等超参数自定义；实现了基于 K-Means 聚类的空间划分与 ann_search 近似扫描算法；并完善了 DISTANCE 距离度量与 LIMIT Top-K 截断逻辑，确保了查询结果的准确性与响应效率。

在系统联动方面，通过 PhysicalPlanGenerator 的优化器路由逻辑，系统实现了查询路径的自动下压：当表定义包含向量索引时，优化器能够智能识别并将物理算子从传统的全表扫描切换为 VectorIndexScan，通过聚类剪枝大幅降低了计算复杂度。同时，完善了 Table 与索引间的增量同步机制，保障了数据在频繁插入与删除下的强一致性。

通过本任务，可以深刻体会到向量数据库内核实现的系统性：其核心不仅在于近似算法的选择，更在于如何将索引机制无缝嵌入到数据库已有的 Parser、优化器、物理算子及事务存储引擎中。本任务不仅实现了高性能的向量检索，更通过算子层面的生命周期管理与防御性编码，显著增强了系统在复杂查询场景下的工程健壮性。


# 附录 A  命令速查与截图清单

## A.1 命令速查

## A.2 截图清单



| 任务点 | 完成目标 |
| --- | --- |
| VECTOR 字段定义 | 支持 ATTR_NAME VECTOR(N)，并支持不带括号的默认维度写法。 |
| 默认维度与上限 | VECTOR 默认维度为 2048，最大维度为 16383，VECTOR() 空括号应报错。 |
| 建表支持 | 支持 CREATE TABLE items(id int, embedding vector(3));。 |
| 插入支持 | 支持 INSERT INTO items VALUES(1, STRING_TO_VECTOR('[1,2,3]'));。 |
| 维度校验 | 插入向量维度必须与字段定义维度一致。 |
| 比较规则 | VECTOR 只能与 VECTOR 做等值比较，不支持与其他类型比较，也不支持大小比较。 |


| 任务点 | 完成目标 |
| --- | --- |
| 距离计算函数 | 实现 DISTANCE(vec1, vec2, method)，支持 COSINE、DOT、EUCLIDEAN（L2）度量。 |
| 类型转换函数 | 支持 STRING_TO_VECTOR(string) 将字符串转为二进制向量；支持 VECTOR_TO_STRING(vector) 逆向转换。 |
| 格式处理 | 支持处理方括号 [] 包围的逗号分隔数值，并自动修剪字符串中的空白字符。 |
| 函数错误处理 | 无法解析为向量值的字符串参数或维度不匹配时，需触发错误提示。 |


| 任务点 | 完成目标 |
| --- | --- |
| 精确距离查询 | 在 SELECT 语句中通过 DISTANCE 函数计算表中向量与给定查询向量的距离。 |
| 维度检查 | 在执行 DISTANCE 查询时，自动校验表字段维度与查询输入向量维度的一致性。 |
| 别名支持 (AS) | 支持通过 AS 为查询列及 DISTANCE 计算结果指定别名，并在输出及排序中使用别名。 |
| 排序支持 (ORDER BY) | 支持对原始向量字段、DISTANCE 函数结果或其别名进行 ORDER BY 升序/降序排序。 |


| 任务点 | 完成目标 |
| --- | --- |
| 索引创建语法 | 支持 CREATE VECTOR INDEX ... WITH (distance=..., type=ivfflat, lists=N, probes=M)。 |
| 近似搜索算法 | 实现 IVF_Flat 索引及其 K-Means 聚类训练，实现基于 probes 簇选择的 ann_search 近似扫描。 |
| LIMIT 截断 | 支持 LIMIT N 关键字，确保在排序结果中正确截断返回 Top-N 条记录。 |
| 优化器下压 | 在优化器中探测 IVF_Flat 索引，智能将 TableScan 替换为 VECTOR_INDEX_SCAN 物理算子。 |


| 项目 | 推荐配置 |
| --- | --- |
| 操作系统 | Windows 10/11 |
| Linux 环境 | WSL2 + Ubuntu-24.04 |
| 容器环境 | Docker Desktop，开启 WSL Integration |
| 源码目录 | ~/MiniOB/miniob |
| Docker 镜像 | miniob-course:latest |
| 开发分支 | feature-vector-storage |


| wsl --list --online
mkdir G:\1\WSL\Ubuntu-24.04
wsl --install --distribution Ubuntu-24.04 --location G:\1\WSL\Ubuntu-24.04 --name Ubuntu-24.04 |
| --- |


| cd ~
pwd
df -h ~
sudo apt update
docker --version
docker ps |
| --- |


| mkdir -p ~/MiniOB
cd ~/MiniOB
cp /mnt/e/1/MiniOB课程环境包.tar.gz ~/MiniOB/
tar -xzf MiniOB课程环境包.tar.gz
ls -lh |
| --- |


| cd ~/MiniOB
docker load -i miniob-course.tar.gz
docker images |
| --- |


| cd ~/MiniOB
git clone https://github.com/oceanbase/miniob.git miniob
git -C miniob submodule update --init --recursive
cd ~/MiniOB/miniob
git checkout -b feature-vector-storage |
| --- |


| cd ~/MiniOB
docker run --rm -it \
  --privileged \
  --name miniob-course \
  -p 6789:6789 \
  -v "$PWD/miniob:/workspace/miniob" \
  miniob-course:latest |
| --- |


| cd /workspace/miniob
bash build.sh debug --make -j"$(nproc)"
cd build_debug
./bin/observer -f ../etc/observer.ini -P cli |
| --- |


| CREATE TABLE t1(id int, name char);
INSERT INTO t1 VALUES (1, 'a');
SELECT * FROM t1;
EXIT; |
| --- |


| cd ~/MiniOB/miniob
code . |
| --- |


| cd /workspace/miniob
bash build.sh debug --make -j"$(nproc)"
cd /workspace/miniob/build_debug
./bin/observer -f ../etc/observer.ini -P cli |
| --- |


| 模块 | 重点文件 | 关注内容 |
| --- | --- | --- |
| 类型枚举 | src/observer/common/type/attr_type.h | 确认 AttrType 中是否已有向量类型，保持枚举命名和全项目使用一致。 |
| 类型注册 | src/observer/common/type/data_type.cpp | 确认新类型是否需要注册到 DataType 工厂或类型系统中。 |
| 向量类型实现 | src/observer/common/type/vector_type.h/.cpp | 实现向量值的比较、格式转换等类型相关逻辑。 |
| 运行时值 | src/observer/common/value.h/.cpp | 确认 Value 如何保存二进制向量数据，以及拷贝、移动、析构是否安全。 |
| 词法/语法 | src/observer/sql/parser/lex_sql.l、yacc_sql.y | 增加 VECTOR、STRING_TO_VECTOR 等关键字和语法规则。 |
| 解析结构 | src/observer/sql/parser/parse_defs.h | 统一维护向量默认维度、最大维度、元素大小等常量。 |
| 建表语句 | src/observer/sql/stmt/create_table_stmt.cpp | 建表阶段校验向量长度和字段元数据。 |
| 插入语句 | src/observer/sql/stmt/insert_stmt.cpp | 插入阶段检查 Value 类型、字段类型和字段长度是否匹配。 |
| 表达式比较 | src/observer/sql/expr/expression.cpp 等 | 限制 VECTOR 只能做 VECTOR 等值比较，拦截大小比较和跨类型比较。 |
| 记录写入 | src/observer/storage/table/table.cpp | 确认 make_record / set_value_to_record 是否能按字段长度写入向量二进制数据。 |


| 测试语句 | 期望结果 |
| --- | --- |
| CREATE TABLE v1(id int, embedding vector(3)); | 成功，字段长度应为 3 × 4 字节。 |
| CREATE TABLE v2(id int, embedding vector); | 成功，默认维度为 2048。 |
| CREATE TABLE v_bad1(id int, embedding vector()); | 失败，空括号非法。 |
| CREATE TABLE v_bad2(id int, embedding vector(16384)); | 失败，超过最大维度 16383。 |


| 测试语句 | 期望结果 |
| --- | --- |
| INSERT INTO vec_insert VALUES (1, STRING_TO_VECTOR('[1,2,3]')); | 成功。 |
| INSERT INTO vec_insert VALUES (2, STRING_TO_VECTOR('[1.5,-2,3.25]')); | 成功，支持小数和负数。 |
| INSERT INTO vec_insert VALUES (3, STRING_TO_VECTOR('[1,2]')); | 失败，维度与 vector(3) 不一致。 |
| INSERT INTO vec_insert VALUES (4, STRING_TO_VECTOR('abc')); | 失败，字符串格式错误。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT * FROM vec_cmp WHERE embedding = STRING_TO_VECTOR('[1,2,3]'); | 允许执行，用于验证等值比较路径。 |
| SELECT * FROM vec_cmp WHERE embedding > STRING_TO_VECTOR('[1,2,3]'); | 失败，VECTOR 不支持大小比较。 |
| SELECT * FROM vec_cmp WHERE embedding < STRING_TO_VECTOR('[1,2,3]'); | 失败，VECTOR 不支持大小比较。 |
| SELECT * FROM vec_cmp WHERE embedding = 1; | 失败，VECTOR 不能和 int 比较。 |
| SELECT * FROM vec_cmp WHERE embedding = 'abc'; | 失败，VECTOR 不能和 char 比较。 |


| 问题现象 | 可能原因 | 处理方法 |
| --- | --- | --- |
| docker: command not found | Docker Desktop 未安装或未开启 WSL 集成。 | 安装 Docker Desktop，并在 Settings → Resources → WSL integration 中勾选 Ubuntu-24.04。 |
| Cannot connect to Docker daemon | Docker Engine 未启动或 WSL 集成中断。 | 重启 Docker Desktop，必要时在 PowerShell 中执行 wsl --shutdown 后重开。 |
| git clone / submodule 失败 | GitHub 网络不稳定。 | 重试、换网络，或使用可用代理镜像；子模块必须拉取完成。 |
| observer 启动后没有 miniob > | 可执行文件异常或构建目录损坏。 | 检查 build_debug/bin/observer 大小，若为 0，删除 build_debug 重新编译。 |
| 在 miniob > 中输入 bash/cd 报 SQL_SYNTAX | 仍处在 SQL 客户端交互界面。 | 输入 EXIT; 回到 Linux Shell 后再执行命令。 |
| 修改 yacc_sql.y 后编译异常 | parser 重新生成或语法规则冲突。 | 检查 token 声明、规则顺序和 yyerror 使用位置。 |
| VECTOR 比较结果不符合预期 | 向量比较函数或表达式类型检查限制不足。 | 在表达式类型检查阶段拦截非法比较，只允许 VECTOR 与 VECTOR 的等值比较。 |


| 模块 | 重点文件 | 关注内容 |
| --- | --- | --- |
| 向量类型基础 | src/observer/common/type/vector_type.h/.cpp | 复用向量解析与存储逻辑，依托STRING_TO_VECTOR已有能力完成字符串向向量二进制数据的转换。 |
| 运行时值 | src/observer/common/value.h/.cpp | 利用Value通用数据结构，兼容存储向量类型、浮点计算结果、字符串类型数据。 |
| 表达式系统 | src/observer/sql/expr/expression.h/.cpp | 新增FUNCTION表达式类型与FunctionExpr自定义函数表达式类，拓展MiniOB原生表达式体系。实现VECTOR_TO_STRING向量转字符串格式化逻辑，以及DISTANCE欧式、余弦、内积三种向量距离算法 |
| 词法/语法 | src/observer/sql/parser/lex_sql.l、yacc_sql.y | 新增VECTOR_TO_STRING、DISTANCE函数关键字，补充对应函数调用的语法解析规则。 |
| 表达式绑定 | src/observer/sql/parser/expression_binder.h/.cpp | 新增函数表达式专属绑定接口，在绑定主逻辑中接入FUNCTION分支。 |
| 计划生成 | src/observer/sql/optimizer/logical_plan_generator.cpp、physical_plan_generator.cpp | 原生计划生成逻辑兼容自定义函数表达式，可自动将包含VECTOR_TO_STRING、DISTANCE的语法树，转换为可执行的逻辑计划与物理计划，无需额外适配即可正常调度函数计算逻辑。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT VECTOR_TO_STRING(embedding) FROM v1; | 成功。 |
| SELECT VECTOR_TO_STRING (embedding) FROM v1 WHERE id=1; | 成功，支持范围查询。 |
| SELECT VECTOR_TO_STRING(vec) FROM v1 WHERE id=4; | 失败，边界超限。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR("[0,0,0]"), "EUCLIDEAN") FROM v1; | 成功 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR("[0,0,0]"), "cosine") FROM v1; | 成功 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR("[0,0,0]"), "DOT") FROM v1; | 成功 |
| SELECT DISTANCE(STRING_TO_VECTOR("[1.01231, 2.0123123, 3.0123123, 4.01231231]"), STRING_TO_VECTOR("[1, 2, 3, 4]"), "COSINE"); | 失败，第一个参数不符。 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR("[0,0,0]"), cosine) FROM v1; | 失败，距离算法类型没有加引号。 |


| 问题现象 | 可能原因 | 处理方法 |
| --- | --- | --- |
| 建表时失败 | 表已存在 | 删除表后重建 |
| SELECT id, VECTOR_TO_STRING(vec) FROM v1失败 | vec不是列名 | 检查表的列名分别是什么 |
| SELECT DISTANCE(STRING_TO_VECTOR("[1.01231, 2.0123123, 3.0123123, 4.01231231]"), STRING_TO_VECTOR("[1, 2, 3, 4]"), "COSINE");失败 | Distance参数不正确 | 将第一个参数设置为表中向量 |
| SELECT VECTOR_TO_STRING(vec) FROM v1 WHERE id=4;失败 | Id可能超限 | 检查表中id范围。 |
| SELECT * FROM items;向量值不显示 | VECTOR_TO_STRING还未生效 | 重新编译文件后再尝试。 |


| 模块 | 重点文件 | 关注内容 |
| --- | --- | --- |
| 向量类型基础 | src/observer/common/type/vector_type.h/.cpp | 复用 STRING_TO_VECTOR 的解析能力，确认向量二进制长度与维度的对应关系。 |
| 运行时值 | src/observer/common/value.h/.cpp | 确认 Value 能够保存 VECTOR、FLOAT、CHAR 等函数参数和返回值。 |
| 表达式系统 | src/observer/sql/expr/expression.h/.cpp | 补充普通函数表达式，用于承载 VECTOR_TO_STRING 与 DISTANCE。 |
| 词法/语法 | src/observer/sql/parser/lex_sql.l、yacc_sql.y | 增加 VECTOR_TO_STRING、DISTANCE、AS、ORDER BY 等关键字和语法规则。 |
| 表达式绑定 | src/observer/sql/parser/expression_binder.h/.cpp | 递归绑定函数参数中的字段表达式，并支持 ORDER BY 使用别名。 |
| SELECT 语句 | src/observer/sql/parser/parse_defs.h、src/observer/sql/stmt/select_stmt.h/.cpp | 保存并绑定 ORDER BY 表达式列表。 |
| 逻辑算子 | src/observer/sql/operator/sort_logical_operator.h | 新增排序逻辑算子，并在 SELECT 逻辑计划中插入。 |
| 物理算子 | src/observer/sql/operator/sort_physical_operator.h/.cpp | 读取子算子结果，计算排序键，并按升序输出。 |
| 计划生成 | src/observer/sql/optimizer/logical_plan_generator.cpp、physical_plan_generator.cpp | 将 ORDER BY 从语法结构转换为逻辑算子和物理算子。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT VECTOR_TO_STRING(embedding) AS vec FROM func_test; | 成功输出 [1,2,3]。 |
| SELECT DISTANCE(embedding, STRING_TO_VECTOR('[1,2,4]'), 'EUCLIDEAN') AS dis FROM func_test; | 成功输出 1。 |
| SELECT DISTANCE(embedding, STRING_TO_VECTOR('[1,2,4]'), 'DOT') AS dis FROM func_test; | 成功输出 17。 |
| SELECT DISTANCE(embedding, STRING_TO_VECTOR('[1,2,4]'), 'COSINE') AS dis FROM func_test; | 成功输出余弦距离结果。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR('[1,1,1]'), 'EUCLIDEAN') AS dis FROM vector_table; | 成功输出每条记录到查询向量的距离。 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR('[1,1]'), 'EUCLIDEAN') AS dis FROM vector_table; | 失败或返回 FAILURE，原因是维度不一致。 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR('[1,1,1]'), 'UNKNOWN') AS dis FROM vector_table; | 失败，原因是距离算法不支持。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT id AS sid, embedding FROM vector_table ORDER BY sid; | 输出列名为 sid，并按照 sid 排序。 |
| SELECT VECTOR_TO_STRING(embedding) AS vec FROM vector_table; | 输出列名为 vec。 |
| SELECT DISTANCE(embedding, STRING_TO_VECTOR('[1,1,1]'), 'EUCLIDEAN') AS dis FROM vector_table; | 输出列名为 dis。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT id, score FROM order_test ORDER BY id; | 按照 id 升序输出。 |
| SELECT id AS sid, score FROM order_test ORDER BY sid; | 按照字段别名 sid 升序输出。 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR('[1,1,1]'), 'EUCLIDEAN') AS dis FROM vector_table ORDER BY dis; | 按照距离 dis 从小到大输出。 |
| SELECT id, DISTANCE(embedding, STRING_TO_VECTOR('[1,1,1]'), 'EUCLIDEAN') AS dis FROM vector_table ORDER BY id; | 按照普通字段 id 排序。 |


| 操作 | 说明 |
| --- | --- |
| git status | 确认当前修改文件。 |
| git add 相关源码文件 | 添加 parser、expr、stmt、operator、optimizer 等任务三相关文件。 |
| git commit | 提交任务三实现。 |
| git archive | 从当前 HEAD 生成源码压缩包。 |
| 复制到挂载目录 | 将压缩包复制到 /workspace/miniob 下，便于退出容器后在 WSL 中找到。 |


| 问题现象 | 可能原因 | 处理方法 |
| --- | --- | --- |
| SELECT VECTOR_TO_STRING(STRING_TO_VECTOR(...)); 返回 SQL_SYNTAX | 当前 MiniOB SELECT 语法通常要求带 FROM 子句。 | 先创建测试表并插入向量，再执行 SELECT VECTOR_TO_STRING(embedding) FROM 表名。 |
| DISTANCE 查询返回 FAILURE | 向量维度不一致、参数类型不正确，或距离算法名称不支持。 | 检查 STRING_TO_VECTOR 输入维度，第三个参数使用 COSINE、DOT 或 EUCLIDEAN。 |
| ORDER BY dis 无法识别 | ORDER BY 阶段没有将别名匹配到 SELECT 列表达式。 | 在 SelectStmt 绑定 ORDER BY 时，先尝试与查询列表达式 name 匹配。 |
| 输出表头没有使用别名 | 表达式绑定阶段覆盖了 AS 设置的名称。 | 绑定字段表达式时，若已有别名应保留别名。 |
| 出现 AddressSanitizer: stack-use-after-scope | 逻辑计划中排序算子生命周期管理错误。 | 将 SortLogicalOperator 作为 ProjectLogicalOperator 的子节点，由 unique_ptr 持有。 |
| bash: SELECT: command not found | MiniOB 已退出，当前在 Linux Shell 中。 | 重新运行 observer，看到 miniob > 后再输入 SQL。 |
| 修改 yacc_sql.y 后编译异常 | token 声明、语法规则或生成文件不一致。 | 检查 lex_sql.l、yacc_sql.y，并重新完整编译。 |
| tar.gz 在 Windows 中找不到 | 压缩包生成在 Docker 容器内部非挂载路径。 | 将压缩包复制到 /workspace/miniob，再退出容器复制到 Windows 下载目录。 |


| 模块 | 重点文件 | 关注内容 |
| --- | --- | --- |
| 词法/语法 | src/observer/sql/parser/lex_sql.l, yacc_sql.y | 新增 WITH, DISTANCE, TYPE, LISTS, PROBES, LIMIT 等关键字；定义 CREATE VECTOR INDEX 及 SELECT ... LIMIT 语法规则。 |
| 元数据管理 | src/observer/storage/index/index_meta.h | .cpp | 增加 lists_、probes_ 和 distance_type_ 参数及其 JSON 序列化逻辑。 |
| 索引结构 | src/observer/storage/index/ ivfflat_index.h | .cpp | 实现 K-Means 聚类训练及 ann_search 近似搜索算子。 |
| 语句结构 | src/observer/sql/parser/parse_defs.h
& src/observer/sql/stmt/create_index_stmt.h | 扩展 SQL 语法树与执行语句，增加向量参数传递支持。 |
| 执行逻辑 | src/observer/sql/executor/create_index_executor.cpp | 执行器调用索引创建接口，并将生成的 IvfflatIndex 实例挂载至 Table 内存索引列表。 |
| 存储引擎集成 | src/observer/storage/table/table.h | .cpp | 新增 add_index 接口；在 insert_record 中同步索引；适配 create_index 工厂 |
| 物理算子与优化器 | src/observer/sql/optimizer/physical_plan_generator.cpp | PhysicalPlanGenerator 作为执行计划构建的核心，负责逻辑算子到物理算子的映射；通过植入索引探测逻辑，自动将全表扫描优化为 VectorIndexScan；并编排算子生命周期，挂载 LimitPhysicalOperator 以构建支持 Top-K 近似搜索的完整物理执行计划。 |
| 表达式计算 | src/observer/sql/expr/expression.cpp | 实现 DISTANCE 和 VECTOR_TO_STRING 函数的计算逻辑，完成距离算法（EUCLIDEAN, DOT, COSINE）的落地。 |
| 数据定义 | src/observer/common/value.cpp | 新增 VECTORS 类型的内存管理（拷贝/析构）与字符串输出逻辑。 |
| 物理算子实现 | src/observer/sql/operator/limit_physical_operator.h | 实现 LIMIT 截断逻辑，通过 count_ 计数并在达到阈值后返回 RECORD_EOF。 |
| 逻辑计划 | src/observer/sql/operator/project_logical_operator.h, sort_logical_operator.h | 在 Project 和 Sort 节点中增加 limit_ 属性以向下层传递截断限制。 |
| 查询语句层 | src/observer/sql/stmt/select_stmt.h | .cpp | 在 SelectStmt 中实现 limit 属性的存储与赋值。 |
| 逻辑计划生成 | src/observer/sql/optimizer/logical_plan_generator.cpp | 在 create_plan 中完成 SelectStmt 到 LogicalOperator 树的构建，通过 set_limit 将查询的 LIMIT 属性下压传递至 Project 和 Sort 逻辑算子，确保后续物理算子能正确截断。 |
| 执行结果处理 | src/observer/sql/executor/sql_result.cpp | 优化 next_tuple 迭代逻辑，增加防御性判空，确保算子执行失败或结束时指针置空，保障执行引擎的稳定性。 |
| 语句构建模块 | src/observer/sql/stmt/create_index_stmt.cpp | 在 CreateIndexStmt::create 工厂方法中完成参数映射，将解析节点 (CreateIndexSqlNode) 的向量参数（is_vector, lists, probes）正确传递并封装至执行语句对象中。 |
| 物理算子实现 | src/observer/sql/operator/vector_index_scan_physical_operator.h | 实现了 VectorIndexScan 算子 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT vector, DISTANCE(vector, STRING_TO_VECTOR("[1.01231, 2.0123123, 3.0123123, 4.01231231]"), "COSINE") AS dis FROM vector_table ORDER BY dis LIMIT 10; | 成功，输出距离最近的10条记录。 |


| 测试语句 | 期望结果 |
| --- | --- |
| CREATE VECTOR INDEX idx1 ON v1(embedding) WITH (lists=10, probes=2); | 成功创建索引，元数据包含 lists=10, probes=2。 |
| CREATE VECTOR INDEX idx2 ON v1(embedding); | 成功，使用默认值 lists=245, probes=5。 |
| CREATE VECTOR INDEX idx_bad ON v1(embedding) WITH {lists=0}; | 失败，参数非法。 |


| 测试语句 | 期望结果 |
| --- | --- |
| SELECT * FROM v1 ORDER BY DISTANCE(embedding, STRING_TO_VECTOR('[1,2,3]'), 'L2_DISTANCE') LIMIT 5; | 成功，执行计划显示 VECTOR_INDEX_SCAN，返回前 5 个近似结果。 |
| SELECT * FROM v1 ORDER BY DISTANCE(embedding, STRING_TO_VECTOR('[1,2]'), 'COSINE'); | 成功，执行余弦距离计算。 |


| 问题现象 | 可能原因 | 处理方法 |
| --- | --- | --- |
| 内存溢出/段错误 (Segfault) | 向量数据在算子迭代过程中，临时 Record 对象析构导致 current_tuple 指向无效地址 | 在 VectorIndexScan 算子中定义成员变量 Record current_record_ 持有数据，确保其生命周期贯穿迭代过程。 |
| LIMIT 截断失效 | LimitPhysicalOperator 未挂载到算子树上，或上层算子未透传 LIMIT 属性。 | 在 LogicalPlanGenerator 中确保 LIMIT 属性正确注入到 Project 和 Sort 节点，并由 PhysicalPlanGenerator 封装 Limit 算子。 |
| 逻辑与物理计划不匹配 | 优化器未正确识别或下压索引，导致执行了低效的全表扫描。 | 检查 PhysicalPlanGenerator 中的 switch-case 分发逻辑，确保所有 LogicalOperator 都有对应的物理转换实现。 |


| # 启动容器
cd ~/MiniOB
docker run --rm -it \
  --privileged \
  --name miniob-course \
  -p 6789:6789 \
  -v "$PWD/miniob:/workspace/miniob" \
  miniob-course:latest

# 编译
cd /workspace/miniob
bash build.sh debug --make -j"$(nproc)"

# 运行
cd /workspace/miniob/build_debug
./bin/observer -f ../etc/observer.ini -P cli

# 退出 SQL 客户端
EXIT; |
| --- |


| 截图编号 | 建议内容 | 说明 |
| --- | --- | --- |
| 图 2-1 | MiniOB 源码拉取过程 | 说明源码准备过程。 |
| 图 3-1 | MiniOB 编译成功 | 显示 build.sh debug --make 编译至 100%，并确认 observer 不是 0 字节。 |
| 图 3-2 | VECTOR 建表验证 | 展示 vector(3)、vector 默认维度成功，vector() 和 16384 失败。 |
| 图 3-3 | STRING_TO_VECTOR 插入验证 | 展示正确向量成功，维度错误和格式错误失败。 |
| 图 3-4 | VECTOR 比较规则验证 | 展示等值比较允许，大小比较和跨类型比较失败。 |

