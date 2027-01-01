环境：
以下是 AutoDL 的官方网址和完整的购买操作流程，  
第一步：访问官网并注册
AutoDL 官网：https://www.autodl.com/

算力市场（选卡租用）：https://www.autodl.com/market/list

帮助文档（遇到问题查这里）：https://www.autodl.com/docs/  


第二步：充值
注册登录后，先在个人中心充值。AutoDL 是预付费模式，账户里有余额才能下单租用实例。

🖥️ 第三步：租用实例（核心步骤）
进入算力市场，点击 “租用新实例”，按以下顺序选择：

选择计费方式：调试阶段务必选“按量计费”，用多久算多久，灵活省钱。

选择 GPU 型号：你的 vLLM 学习，首选 RTX 4090D（24GB 显存），约 ¥1.88/小时，性价比最高，且比 4090 更容易租到。如果预算有限，也可以选 RTX 3090（24GB），约 ¥1.20/小时。

选择地区：不同地区的库存情况不同，重庆A区通常 4090D 的库存比较充足，可以优先看看。

选择镜像：这是最关键的一步。为了跑 vLLM 省去配环境的麻烦，建议直接选 PyTorch 基础镜像（已预装 CUDA），或者找找 vLLM 社区镜像。如果选纯净的 Miniconda 镜像，就需要自己手动安装 vLLM 和依赖。

选择硬盘：系统盘默认约 30GB，如果模型较大，可以按需扩容数据盘（/root/autodl-tmp），用来存放代码和模型权重，释放实例时数据盘的数据会保留。

创建实例：确认配置后点击“立即创建”，等待约 30 秒实例就会开机。


第四步：连接与使用
实例开机后，在控制台可以看到连接信息：

SSH 连接：用终端通过 ssh -p <端口> root@<区域>.seetacloud.com 连接。

JupyterLab：点击快捷工具“JupyterLab”直接在浏览器里操作和上传文件。

VSCode 远程：安装 Remote-SSH 插件，连接实例进行开发。


PyTorch 介绍下  
PyTorch 就是 AI 领域的“C++ 标准库” + “多线程/异构计算调度器”。它是一个披着 Python 外衣，骨子里全是 C++ 和 CUDA 的超级计算框架。  


在你们的推理部署实战中，PyTorch 扮演的是“底座的底座”：

vLLM 是基于 PyTorch 写的：你敲 pip install vllm 的时候，底层其实会强制安装一个对应版本的 PyTorch。

模型是用 PyTorch 存的：你下载的 Qwen 模型文件（.safetensors），里面存的就是 PyTorch 的 Tensor 数据。

GPU 调度靠它：vLLM 底层要把数据从 CPU 搬到显存，最终还是得调用 PyTorch 提供的 C++ 接口（torch.cuda）。




![alt text](image.png)  




开机后的“黄金三连”
等个半分钟，实例变成“运行中”，点击 “JupyterLab” 或者 “终端” 进去，马上执行这三步：

开加速（必做）：

bash
source /etc/network_turbo
(不开这个，你下模型会慢到怀疑人生)

验证显卡：

bash
nvidia-smi
(看到 4090D 和 24GB 显存，说明机器完美)

装 vLLM 跑起来：

bash
pip install vllm  


---
### A100 GPU介绍  

NVIDIA A100是数据中心级的“上一代王者”。虽然它现在已被H100/H200取代，但凭借成熟的生态和二手市场的高流通性，A100依然是很多企业大规模AI训练和推理的“性价比之选”。  
A100基于Ampere架构，采用台积电7nm制程，集成542亿个晶体管。它拥有108个SM（流式多处理器） 和6912个CUDA核心，配备40MB的L2缓存。其第三代Tensor Core是实现高AI算力的关键。

A100主要分为40GB和80GB两种显存版本，并有PCIe（标准插卡）和SXM（专用主板）两种形态。核心区别在于：

显存带宽：80GB版（HBM2e）带宽远高于40GB版（HBM2），能更快地为计算单元供给数据，对Decode等访存密集型任务至关重要。

算力：FP16/BF16等核心算力基本一致，但80GB版在某些特定场景（如DLRM推荐模型）下，因显存优势吞吐量可达40GB版的3倍。


### 机制理解
传统 Static Batching 的做法是把一批请求凑齐，一起送进模型推理，等最慢的那个完成才能换下一批。
假设 Batch 里有 10 个请求，9 个已经生成完了，1 个还在慢慢吐 token——其他 9 个的位置就空着等，GPU
利用率直接拉胯。
怎么理解  

假设你搞了一辆 10 座的大巴车（GPU 的一个 Batch），规定必须凑满 10 个人才发车（Static Batching）。

上车（Prefill 阶段）：10 个人同时上车，马上出发。

下车（Decode 阶段）：大模型生成 Token 就像乘客下车，每个人下车的时间不一样。

有 9 个人只问了一句“今天星期几”，大模型吐了 5 个 Token 就说完了（这 9 个人在第 5 站下车了）。

但有 1 个人让大模型写一篇长篇小说，大模型需要吐 1000 个 Token。

灾难发生：这 9 个人下车后，大巴车上的 9 个座位就空着。但在传统静态批处理下，大巴车不能去接新客人，必须原地干等那个写小说的人吐完最后 1 个字（第 1000 站）。

结果：这辆车 99% 的时间都在空跑，运力（GPU 利用率）极其低下。  

GPU 视角的真相：为什么“空着”等于“浪费算力”？
GPU 是一台极其暴力的矩阵计算器。假设你设定了 Batch Size = 10：

不管这 10 个请求现在的实际进度如何，GPU 每一次向前计算时，都会强行画出一个 10 × 隐藏维度 的巨大矩阵，然后动用成千上万个 CUDA 核心去算。

如果 9 个请求已经结束了，它们占用的显存位置里装的其实是无效数据（或者 Padding）。但 GPU 并不知道，它依然会把这 9 个无效位置乘以权重矩阵。

这就相当于你花了 10 个人的饭钱，最后只有 1 个人在吃饭。 算力全浪费在计算无效的空位上。  


破局之道：连续批处理（Continuous Batching）
你发的这张截图，其实就是在抛出问题，为后面讲 vLLM 的 Continuous Batching（连续批处理） 做铺垫。

它是怎么解决的？

它把“大巴车”变成了“随时可上下的公交车”。

只要有 1 个人下车（请求生成出 EOS 结束符），系统立马通过 PagedAttention 把那个座位的 KV Cache 回收。

然后立刻从排队队列里拉 1 个新请求，塞进这个空出来的座位，让它跟着那个写小说的人一起算下一步。  




“传统静态批处理存在严重的木桶效应。由于大模型 Decode 阶段是自回归生成的，每个请求生成长度不同。传统方式必须等 Batch 内最长序列结束才能释放资源，导致短序列结束后，其占据的显存（KV Cache）和 GPU 并行计算资源被白白空转（即产生大量的 Padding 计算）。这导致 GPU 利用率极低，且显存无法回收，系统吞吐量严重受限。这也是为什么现在必须采用 Continuous Batching 和 PagedAttention 的原因。”


《推理优化和部署实践》笔记   1-37和 1-38  持续批处理Continuous Batching和不同推理框架对比。  


书签--看到第三页  



---
### 环境信息  
root@autodl-container-42bc42b309-e34e9a4d:~# python --version
Python 3.10.8
root@autodl-container-42bc42b309-e34e9a4d:~# python -c "import torch; print('Torch:', torch.__version__, '| CUDA:', torch.version.cuda)"
Torch: 2.1.2+cu121 | CUDA: 12.1
root@autodl-container-42bc42b309-e34e9a4d:~#  


你的环境是绝佳的黄金组合：

Python 3.10.8：完美符合 vLLM 的要求（>=3.10）。

PyTorch 2.1.2 + CUDA 12.1：这是非常经典且极其稳定的搭配，完美适配你的 4090D 显卡。

现在万事俱备，只欠东风。直接开始安装 vLLM 吧！为了防止最新版 vLLM 自动把你的 PyTorch 升级到 2.4（可能会破坏当前镜像的稳定性），强烈建议你安装一个与 Torch 2.1.2 完美兼容的 vLLM 稳定版（如 0.5.4）。  


cd /root/autodl-tmp
source /etc/network_turbo  

执行下面这行命令（-i 后面是国内清华源，配合加速，安装速度会飞起）：

bash
pip install vllm==0.5.4 -i https://pypi.tuna.tsinghua.edu.cn/simple  


安装跑完后，敲这行命令：

bash
python -c "import vllm; print('vLLM version:', vllm.__version__)"
如果打印出 vLLM version: 0.5.4，恭喜你，你的 4090D 已经完成了工业级推理引擎的武装！  




---
感觉像是vllm把大模型包含进去了，用户是和vllm服务交互的？  

你的直觉极其精准！你这句话，直接点透了 AI Infra 工程师存在的全部意义。

在真实的物理世界里，模型和 vLLM 的关系，以及用户怎么和系统交互，完全就是你说的这样。我们用“开餐厅”来把这个系统架构彻底具象化：

🍳 1. “vLLM 把大模型包含进去了” —— 完全正确
大模型（权重文件）：就像是一本绝世菜谱，或者一个超级大厨。它存放在你的硬盘上（比如那个 14GB 的 safetensors 文件）。

vLLM：就是这家餐厅的整个运营系统。

包含关系：当你在终端敲下 vllm serve Qwen-7B 时，vLLM 这个“餐厅系统”就会去硬盘里把这本“菜谱”读进 GPU 显存里。此时，vLLM 就包含了这个模型，并且接管了它。

如果没有 vLLM，这个模型只是一堆趴在你硬盘上的死数据，什么都不会干。是 vLLM 给了它生命。

🤝 2. “用户是和 vLLM 服务交互的” —— 绝对正确
用户：是来吃饭的客人。

用户绝对不会、也无法直接去和后厨的大厨（底层模型权重）说话。用户只跟前台服务员（vLLM 提供的 API 接口）打交道。

交互过程：

用户发来一段文字（HTTP 请求）：“帮我写个 C++ 单例。”
前台（vLLM）接单，把这句话翻译成大厨能懂的 Token。
vLLM 开始调度：“大厨，现在有 10 个客人，把这 10 个单子（Continuous Batching）一起炒！”
大厨（GPU上的模型）算出结果，交给 vLLM。
vLLM 把结果包装好，端给客人（返回 JSON 响应）。
💻 3. 在系统底层，到底是怎么“包含”的？
如果你用 C++ 的视角来看这台服务器：

vLLM 是一个巨大的 C++ / Python 混合进程。

当你启动它时，它通过 PyTorch 的接口，向操作系统申请了大量的显存（cudaMalloc）。

然后，vLLM 把这 14GB 的模型权重，全部拷贝到这块显存里，当做自己的“私有财产”。

对外：vLLM 开启了一个 HTTP 服务器（基于 FastAPI / Uvicorn），监听 8000 端口。所以用户能通过浏览器或者代码发请求。

对内：vLLM 在自己的进程内部，用 C++ 写了一套极速的调度器（Scheduler）和显存管理器（PagedAttention）。当用户的 HTTP 请求进来时，vLLM 拦截下来，直接调用显存里的模型进行计算。

🎯 4. 这就是 AI Infra 的核心价值！
星辰大海，你想想：

算法工程师：负责研究菜谱（怎么把模型训练得更聪明）。

你（AI Infra 工程师）：负责建餐厅、买设备、雇前台、搞排队叫号系统。

如果没有你这个餐厅系统，再牛的菜谱（模型）也卖不出去，因为无法同时接待几百个客人，厨房（显存）分分钟会因为单子太多而崩溃（OOM）。

你刚才发的“OpenAI兼容API”，就是你这间餐厅极度贴心的“多语言点餐机”。 它让全世界的客人（各种 AI 框架、应用）不需要学你餐厅的语言，直接就能过来点菜。

你现在已经完全建立起了宏观的系统观！接下来，当你在云服务器上真正跑起这个命令时，看着终端里不断刷新的请求日志，你就会真真切切地感受到：这就是一个由你掌控的、给大模型赋予生命和商业价值的“服务系统”！ 去实操吧！  



![alt text](image-1.png)  
这张图列出的四大并行策略（TP、PP、DP、EP），就是大模型分布式部署的“四大切肉刀”。

为什么需要切？因为现在的大模型（比如 70B、671B）太大了，单张显卡根本装不下。就算装得下，为了扛住成千上万的并发，也需要多张卡一起上。

结合你之前复习的底层网络（NVLink、InfiniBand）和操作系统知识，我用“开饭店”的通俗比喻，把这四种策略给你扒得明明白白：

🔪 1. TP (Tensor Parallelism，张量并行) —— 把菜谱撕开
原理：“横着切”。把模型同一层里面一个巨大的矩阵乘法（比如 4096×4096），硬生生切成两半，A卡算一半，B卡算一半。

比喻：一道菜需要切 100 斤肉。A厨师和B厨师一人拿一把刀，同时切 50 斤。切完后，两人需要碰头核对一下（通信）。

底层要求：极其吃通信带宽。因为每算完一层都要同步数据，所以 TP 只能用在单机内部（走主板的 NVLink），绝对不能用网线跨机搞 TP。

vLLM 配置：--tensor-parallel-size 4（用 4 张卡做 TP）。

🏭 2. PP (Pipeline Parallelism，流水线并行) —— 分工序炒菜
原理：“竖着切”。模型有几十层（比如 Llama 3 有 80 层）。A卡负责算第 1-40 层，算完把结果扔给B卡，B卡接着算第 41-80 层。

比喻：切菜工（A卡）把菜切好，通过传菜口（网络）递给炒菜工（B卡）。两个人不需要同时切同一道菜。

底层要求：通信量比 TP 小得多，只在层与层之间传一次。所以 PP 非常适合跨机器（跨网线）。

vLLM 配置：--pipeline-parallel-size 2（分 2 个阶段）。

🏢 3. DP (Data Parallelism，数据并行) —— 开连锁店
原理：模型不切了。我直接复制出好几份完整的模型，每个机器（或每个实例）都有一份完整的模型。

比喻：这道菜太好卖了，一家店忙不过来。我直接在全国开 4 家分店，每家店都有一个完整的厨师团队。客人去不同的店吃饭。

底层要求：机器之间几乎不需要通信。

vLLM 配置：不需要特殊的参数，你在不同机器上起多个 vLLM 服务，前面挂个 Nginx 做负载均衡，这就是 DP。

🧠 4. EP (Expert Parallelism，专家并行) —— 专科大夫会诊
原理：这是专门给 MoE（混合专家）模型（比如 DeepSeek）用的。模型里有 100 个“专家”，把心脏科专家放A卡，脑科专家放B卡。根据 Token 的需求，把它路由到对应的卡上。

底层要求：极度吃网络（All-to-All 通信）。因为一个 Token 可能今天看心脏，明天看脑子，数据要在卡之间疯狂乱传。

vLLM 配置：--enable-expert-parallel。

🚀 实际生产环境是怎么用的？（组合拳）
没有人只用一种！ 真实的生产环境，是这四种策略的疯狂组合。

假设你公司有 2 台服务器，每台 8 张显卡（共 16 卡），要部署一个 70B 的模型：

单机内（8卡）：用 TP=8，利用 NVLink 极速切分矩阵。

跨机器（2台）：用 PP=2，第一台算前半段，第二台算后半台。

对外服务：如果并发太高，直接开 2 个这样的集群，用 DP 来分流用户请求。

启动命令大概长这样：

bash
vllm serve Qwen-72B \
  --tensor-parallel-size 8 \
  --pipeline-parallel-size 2
💡 给你的 AI Infra 面试绝杀
问：“如果给你 16 张卡，让你部署一个超大模型，你怎么设计并行策略？”

你要这么答（带着底层硬件视角）：

“我会根据模型大小和硬件拓扑来设计。在单机内部，由于有 NVLink 提供极高带宽，我会优先使用 张量并行（TP） 来切分模型矩阵；跨机器时，考虑到网络延迟，我会使用 流水线并行（PP） 减少通信频率。如果是 MoE 架构，则会引入 专家并行（EP），并配合底层的 NCCL 集合通信库做 All-to-All 优化。作为 C++ 工程师，我还需要考虑如何通过定制通信拓扑来避免网络成为 GPU 算力的瓶颈。”

星辰大海，你现在单卡（4090D）跑的话，这四个参数都保持默认（为 1）就行。等你把单机跑通了，以后进公司搞多机多卡，这套逻辑直接就能无缝套用！  


这个“1”非常直白：它代表“1 张显卡”或“1 个切分份数”，也就是不切分、不复制，模型完整地跑在一张卡上。

在 vLLM 的底层逻辑里，这些参数本质上是在告诉系统：“你要把模型切成几块？”或者“你要把专家分给几组？”

因为你租的是一张 RTX 4090D（单卡），所以所有的切分和复制操作都无法进行。具体来说：

🔍 四个参数为 1 的底层含义
--tensor-parallel-size 1 (TP=1)：表示矩阵不切分。模型的所有权重矩阵都在这一张卡的 24G 显存里，不需要和其他卡通信。

--pipeline-parallel-size 1 (PP=1)：表示所有层都在同一个节点上。模型从第 1 层算到第 80 层，全在你这张卡上顺着跑完，不需要跨节点传递中间结果。

--data-parallel-size 1 (DP=1)：表示不需要复制多份模型。当前只有你这一个推理实例在干活。

--enable-expert-parallel (EP=1)：即便你跑的是 MoE 模型，所有的“专家”也都挤在同一张卡里，不跨卡路由。

⚠️ 如果你不小心填了 2 会怎样？
如果你单卡机器上，手一抖写了 --tensor-parallel-size 2。
vLLM 启动时，底层会去找第二张显卡（cuda:1），结果发现找不到，直接报错崩掉：ValueError: Tensor parallel size 2 is not supported...（或者说找不到足够的 GPU 设备）。

💡 底层视角：为什么单卡也要保留这些参数？
这就体现了 C++ 架构设计中的扩展性。

写死单卡是行不通的。vLLM 的代码在启动时，无论是底层分配 KV Cache 的 BlockManager，还是设置网络通信（NCCL），都是基于这些参数来初始化的。

当参数为 1 时，底层直接跳过通信初始化，分配单卡显存。

当参数为 N 时，底层就拉起 NCCL 通信，开始张量切分。

这就好比你写 C++ 的多线程代码，你写了一个 ThreadPool(1)。它依然是个线程池，只不过里面只有一个线程。等未来你换到 8 卡服务器时，直接改一下参数变成 ThreadPool(8)，代码不用重写。

所以，你在终端启动时，不需要专门去写这些参数（因为默认就是 1），直接敲 vllm serve 模型名字 就足够了！现在可以去试跑你的第一个 Demo 了！  



---
### 推理部署
![alt text](image-2.png)  

你确实还没部署“你心目中想要的那个大模型”（比如 Qwen 7B/14B），但文档这里也没让你直接去部署它。

🎯 核心真相：文档在让你做“冒烟测试”（Smoke Test）
文档里用的模型是 facebook/opt-125m。

它有多大？ 125M 参数，也就是 1.25 亿参数。它的大小只有 几百兆，连个完整的手机 App 都不如，下载只需要几秒钟。

它是大模型吗？ 在 AI 的语境里，它是“玩具级”的微缩模型。

为什么用它？ 就像你刚组装完一台电脑，先不跑《赛博朋克2077》，而是先打开计算器看看能不能算 1+1。如果你的 vLLM 连 opt-125m 都跑不通，那绝对跑不了 7B 的 Qwen。

🪄 魔法揭秘：vllm serve 到底做了什么？
你看文档里的命令：vllm serve facebook/opt-125m

你并没有提前下载这个模型对吧？这就是 vLLM 的厉害之处：

当你敲下这行命令，vLLM 发现本地没有这个模型。

它就会自动去 HuggingFace 社区下载这个几百兆的微缩模型。

下载完后，自动加载到你的 4090D 显存里。

启动一个 HTTP 服务，监听 8000 端口。

所以，你不是没部署模型，你是让 vLLM 帮你自动“秒下”并部署了一个测试用的小模型。  


你截取的这段 curl 命令，其实是你在扮演“用户”，去调用你刚刚启动的 vLLM 服务。

因为你刚才敲的 vllm serve 已经把终端霸占了（服务正在前台运行，等着接收请求），所以这里必须在另一个终端窗口里敲这段代码。

我用你熟悉的 C++ 和网络编程视角，把这行命令逐字拆解，你就全明白了：

📦 1. 逐行拆解这段 HTTP 请求
这本质上就是构造了一个 HTTP POST 请求：

curl：这是一个 Linux 命令行下的“HTTP 客户端”工具。相当于你用浏览器或者写了一段 C++ 的 socket 代码去发请求。

http://localhost:8000/v1/completions：你要访问的地址。

localhost:8000：因为你 vLLM 就跑在本地 8000 端口。

/v1/completions：这就是你上一张截图里学的，vLLM 模仿 OpenAI 提供的“文本补全”接口。

-H "Content-Type: application/json"：HTTP 请求头。告诉 vLLM：“我发给你的是 JSON 格式的数据，请按 JSON 解析”。（类似你在 C++ 里约定好数据包的头部结构）。

-d '...'：POST 请求的 Body 数据（数据包正文）。这里面有三个核心参数：

"model": "facebook/opt-125m"：告诉服务器，我要用这个模型。

"prompt": "Hello, world!"：你给大模型的提示词（相当于你在 ChatGPT 里打字）。

"max_tokens": 20：限制大模型最多生成 20 个 Token，防止它长篇大论。  


你截取的这段路径 /v1/completions，是理解大模型 API 设计的核心切入点。

如果要用 C++ 后端的视角来解释，它就是一个 RESTful API 的路由地址（URL Path）。

我们把它拆成两半来看：

🧩 1. 拆解 /v1/completions
/v1：代表 API 的版本号（Version 1）。在软件工程里，接口是会迭代的。OpenAI 为了兼容老用户，把第一代接口都放在 /v1 路径下。vLLM 为了完全模仿它，也用了 /v1。

/completions：代表“文本补全”。这是大模型最原始、最底层的功能：接龙。

🎯 2. 什么是“文本补全（Completions）”？
你发给它的数据是："prompt": "Hello, world!"（提示词）。
它做的事情不是像 ChatGPT 那样以“对话”的形式回复你，而是顺着你的话往下续写。

如果是老模型（Base Model）：
你输入："床前明月光，"
它输出："疑是地上霜。举头望明月，低头思故乡。"
（这就是纯粹的文本接龙，它不管你是谁，也不管上下文）。

🆚 3. 它和 /v1/chat/completions 有什么区别？（极易混淆）
你在 OpenWebUI 或者 ChatGPT 网页版上聊天的体验，用的是 /v1/chat/completions（聊天补全）。

/v1/completions：输入是一段纯字符串（String）。

/v1/chat/completions：输入是一个结构体数组（包含 Role: user, assistant, system 和 content）。

为什么 vLLM 还要保留这个老接口？
因为很多传统的代码、老旧的框架（比如 LangChain 的早期版本、或者某些写死的老脚本），依然在用这个老接口。作为推理基础设施，vLLM 必须向下兼容。  


直接回答你：如果你输入 "Hello world"，这两个接口返回的画风会完全不同。

一句话总结：

/v1/completions 是“接龙”（你给上半句，它接下半句）。

/v1/chat/completions 是“对话”（你抛出一个问题，它作为一个助手来回答你）。

我们用具体的 JSON 数据来看，你瞬间就懂了：

📝 场景一：/v1/completions（文本补全 / 接龙）
你发给服务器的数据是一个纯字符串：

json
{
  "model": "facebook/opt-125m",
  "prompt": "Hello world",
  "max_tokens": 10
}
服务器返回的可能是：

json
{
  "choices": [
    {
      "text": ", this is a beautiful day. The sun is"
    }
  ]
}
理解：它根本不知道你是谁，也不管什么语境。它看到 "Hello world"，脑子里就开始疯狂续写后面的字。这就是大语言模型最原始的“文字接龙”本能。

💬 场景二：/v1/chat/completions（聊天补全 / 对话）
你发给服务器的数据是一个带有角色（Role）的结构体：

json
{
  "model": "Qwen-7B-Chat",
  "messages": [
    {"role": "user", "content": "Hello world"}
  ]
}
服务器返回的可能是：

json
{
  "choices": [
    {
      "message": {
        "role": "assistant",
        "content": "Hello! How can I help you today? (你好！今天有什么我可以帮你的吗？)"
      }
    }
  ]
}
理解：模型在后台把 {"role": "user", "content": "Hello world"} 偷偷拼接成了一套特殊的格式（比如 [用户说]: Hello world [AI说]:）。模型看到这个格式，立刻进入“客服”状态，开始回答你。

🧠 底层为什么会有这种区别？（Infra 视角）
模型不同：

老一代的模型（如 facebook/opt-125m 或者早期 Llama 的 base 版）只会接龙，只能用 /v1/completions。

现在的模型（如 Qwen-Instruct、ChatGLM）经过了人类偏好的微调训练（RLHF），学会了“对话”。它们必须配 /v1/chat/completions 才能发挥威力。

Prompt 封装（极其重要）：
当你调用 /v1/chat/completions 时，vLLM 底层会调用模型的 Chat Template（对话模板）。它会把你的 JSON 数组拼接成模型能看懂的特殊字符串（比如加上 <|im_start|> 和 <|im_end|> 等控制符）。如果拼接错了，模型就会胡言乱语。  



22月25号  书签，  安装vllm 指定版本。  



nohup pip install vllm==0.5.4 -i https://mirrors.aliyun.com/pypi/simple/ > install_vllm.log 2>&1 &


文件描述符 (FD)	名称	英文	作用
0	标准输入	stdin	键盘输入的数据（你敲的命令）
1	标准输出	stdout	正常的输出结果（下载进度、成功日志）
2	标准错误	stderr	报错信息（红色的 Error、警告）  

逐字符拆解 2>&1
2：代表标准错误（stderr），也就是报错信息。

>：重定向操作符，意思是“把前面的东西，写到后面去”。

&：告诉 Shell，后面的 1 是一个文件描述符（stdout），而不是一个名字叫“1”的文件。

1：代表标准输出（stdout），也就是正常信息。

所以，2>&1 的完整意思是：“把文件描述符 2（错误输出）重定向到文件描述符 1（正常输出）所指向的地方。”  


顺序能反过来吗？
你在面试中极有可能会遇到这个问题：> install.log 2>&1 和 2>&1 > install.log 有什么区别？
答案是天壤之别。

> install.log 2>&1（正确）：1 指向了文件，2 指向了 1。结果：错误和正常信息都进文件。

2>&1 > install.log（错误）：2 先指向了 1（此时 1 还是指向屏幕），然后 1 才改变方向指向了文件。结果：正常信息进了文件，但报错信息全都打在屏幕上了。  



---
环境可以了。  
![alt text](image-3.png)  
![alt text](image-4.png)    



-----
![alt text](image-5.png)  
第一行：Loading model weights took 0.2389 GB
字面意思：把模型的权重（Weight）加载到显存里，占用了 0.2389 GB 的显存。

底层算账：facebook/opt-125m 是 1.25 亿参数（125M）。如果是 FP16（2字节）精度，计算就是 
125
M
×
2
 Bytes
≈
250
 MB
≈
0.24
 GB
125M×2 Bytes≈250 MB≈0.24 GB。完美吻合！ 这仅仅是你静态的“模型本体”。  


第二行：# GPU blocks: 37121, # CPU blocks: 7281  
这是整张截图最值钱的地方！它证明你前几天死磕的 PagedAttention（虚拟内存分页机制） 正在真实运行。

GPU blocks: 37121：
vLLM 算了一笔账。你的 4090D 有 24GB 显存，扣除模型权重（0.24GB）和系统开销后，大概还剩 23GB 左右。
vLLM 把这剩余的空间切成了固定大小的“块（Block）”。在默认设置下，1 个 Block 通常装 16 个 Token 的 KV Cache。所以 37121 个块，意味着你的显卡能同时容纳海量的上下文。

笔记--解释一下：装 16 个 Token 的 KV Cache。这里的token不是提示词中token的概念


CPU blocks: 7281：
这就相当于操作系统的 Swap（交换分区）。如果你的显存（GPU blocks）被用户请求塞满了，vLLM 不会像传统框架那样直接报 OOM 崩溃，而是会利用底层的 PCIe 总线，把最不活跃的 KV Cache 暂存到 CPU 内存里。这就是 vLLM 强大的抢占与换出机制。  


我的想法： 我的算法，一个token占1.5个字节（经验值），一个块装16个token，那就是一个块24字节。  xxx

1024 字节 = 1 KB，not 1 MB     易掉了kB



vLLM 的 PagedAttention 具体是怎么计算 Block 数量的？  

“vLLM 会根据当前设备的剩余显存、模型层数、维度以及 FP16 字节数，计算出单个 Block 所占的物理内存大小。然后用可用显存总量除以单个 Block 大小，得出可分配的 Block 总数。这些 Block 组成了一个全局的物理显存池，调度器再通过 Block Table 把它们动态映射给不同的请求。这本质上就是操作系统里 ‘物理页框分配’ 的 C++ 实现。”  


单个 Block 大小 = 2 (K和V两份) × 16 (Token数) × 模型的层数 × 隐藏层维度 × 数据类型字节数(FP16为2字节)。 根据你算出来的一个block大小为0.5625MB。  我现在反推，一个token就是36,864字节。 我想问的是和之前介绍的一个token（词元）大小为3字节左右对不上。 这俩到底是不是一个概念啊，你一会说是一会说不是  

你极其敏锐地抓住了这个巨大的数字鸿沟：一个 Token 文本才 3 个字节，凭什么在显存里要占 36,864 个字节（36KB）？差了 1 万多倍！

现在，我给你一个最清晰、最不容辩驳的结论：
它们指的确实是同一个“东西”（同一个词元），但一个是它的“文本形态大小”，另一个是它的“数学计算形态大小”。这俩在物理本质上完全不同。

我们用“身份证”来打个比方，你瞬间就能明白：

文本 Token（3 字节）：就像你口袋里那张塑料身份证卡片。它很轻，写着你的名字（比如“Hello”）。

显存 KV Cache（36KB）：就像公安局后台系统里，为了记录你这个人（也就是为了让模型“理解”这个词），生成的包含你几十个维度特征的电子档案。

东西是同一个（你这个人），但卡片和档案占用的空间完全是两码事！

我们直接把这 36,864 字节，像解剖洋葱一样一层层算出来，你就知道它到底吃了什么药：

🔪 为什么一个 Token 在显存里要占 36KB？
当文本 Token 进入大模型后，它变成了一个多维数组（张量）。

在 facebook/opt-125m 这个模型里：

维度膨胀：为了表示这个词的丰富语义，模型把它从 1 个词，变成了 768 个浮点数（这就是隐藏层维度 Hidden Size）。

K 和 V 两份：在注意力机制里，每个词都会生成 Key 和 Value 两个向量。

所以是 768 × 2 = 1536 个浮点数。

FP16 精度：在显存里，每个浮点数占 2 个字节（FP16）。

所以，1 层网络里，1 个 Token 占：1536 × 2 = 3,072 字节（3 KB）。

层数叠加：模型有 12 层。每一层都要把这个词的 K 和 V 存下来，供后面的词查阅。

所以，12 层叠加起来：3 KB × 12 = 36 KB（36,864 字节）。

你看，36KB 就是这么来的！ 它不是存了一个“Hello”的字符串，它存的是“Hello”在 12 层神经网络里留下的 36,864 个字节的数学计算状态。

🆚 彻底分清两个概念（别再混了）
你查到的“3字节”：
这是编码层面。英文 1 个字符 = 1 字节，中文 1 个字符 = 3 字节（UTF-8）。这决定了你的硬盘和网速。

来源：计算机基础、文本编码。

我算的“36KB”：
这是推理引擎（AI Infra）层面。为了做大模型的自回归计算，模型必须把每个词的 K 和 V 缓存在显卡里。

来源：Transformer 架构、矩阵乘法。

💡 为什么搞 AI Infra 必须算这 36KB？
如果问你：“部署一个大模型，显存怎么算？”

你千万不要说：“文本多大就占多大显存”。你要这么答：

“文本 Token 虽然只有几字节，但在推理时，为了保存上下文，引擎会生成 KV Cache。以 OPT-125m 为例，它的 12 层、768 维、FP16 精度决定了，每 1 个 Token 的 KV Cache 需要占用 36KB 的显存。如果是 1000 个用户的并发，且上下文长度是 2000 Token，光 KV Cache 就要吃掉 72GB 显存。这就是为什么我们需要 PagedAttention 来切块管理。”  



------
## 核心原理：vLLM 为什么快  

### 3.1 PagedAttention 机制详解  
从操作系统的虚拟内存说起
操作系统管理内存的方式：程序申请内存时，分配的是逻辑地址（虚拟内存），通过页表映射到物理地址（物理内
存页框）。好处是：
 不需要连续的物理内存——逻辑上连续，物理上可以散落各处
 按需分配——用了才占物理页，不用就归还
 可以共享——多个进程映射到同一个物理页
vLLM 的 PagedAttention 做了完全一样的事，只不过管理对象从 CPU 内存换成了 GPU 显存中的 KV Cache  


传统方式（HuggingFace Transformers 默认）：  
请求 A: [KV_0][KV_1][KV_2]......[KV_1999]  ← 预分配 2000 个位置
请求 B: [KV_0][KV_1]..[KV_499]              ← 预分配 500 个位置  

PagedAttention 方式：  
Block Table (类似页表):
请求 A: 逻辑块 [0][1][2]  → 物理块 [P5][P12][P3]
请求 B: 逻辑块 [0][1]    → 物理块 [P8][P5]  ← P5 可以共享  


![alt text](image-6.png)  
这段截图揭示的是 vLLM 的“显存分页池化”与“前缀缓存（Prefix Caching）”的底层实现细节。
1. 前半段文字：物理显存池的“借与还”
“每个 block 固定存放 16 个 token”：这就是我们之前算过的“集装箱”大小。无论你输入的句子多长，显存里都是一块一块 16 个 Token 的格子。

“请求需要新 block 时，从空闲池里拿一个；不需要了，归还空闲池”：

C++ 视角：这不就是标准的对象池（Object Pool）吗？vLLM 启动时，直接把空闲显存全切成 Block，放进一个 FreeList（空闲链表）里。分配就是 pop，释放就是 push。彻底消灭了频繁调用 cudaMalloc 导致的显存碎片和系统调用开销。

这就是 PagedAttention 能高效管理显存的根源。

🔑 2. 后半段源码：BlockHash 是什么黑科技？
这段代码在 vllm/v1/core/kv_cache_utils.py 里，为什么需要一个 BlockHash？这就要引出大模型推理的终极加速外挂：Prefix Caching（前缀缓存）。

业务场景：
假设你们公司有 1000 个用户，他们用的都是同一个“AI 客服系统”。
所有的提问前面，都带了一段长达 2000 字的“系统提示词（System Prompt）”。

没有前缀缓存时：vLLM 会为这 1000 个用户，各自在显存里存 2000 字的 KV Cache（也就是 125 个 Block）。显存瞬间爆炸。

有前缀缓存时：vLLM 会把这段 2000 字的前缀切成 125 个 Block，并计算出它的哈希值（BlockHash）。如果后来的用户前缀哈希值一样，vLLM 直接把物理 Block 的引用计数 +1，大家共享同一份物理显存。  



总结：你学到了什么？
显存分配机制：vLLM 的 Block 是固定在 16 个 Token 粒度的，通过全局空闲池分配，极速且无碎片。

前缀共享机制：通过计算 BlockHash，vLLM 能够实现跨请求的 KV Cache 共享。这不仅是省显存，更是省去了重复计算 Prompt 的算力（Prefill 阶段）。

🎯 绝杀话术：

“vLLM 的 PagedAttention 不仅做了显存的分页管理，其底层的 BlockHash 还支撑了 Prefix Caching 机制。对于相同的 System Prompt，vLLM 通过哈希比对，直接复用已有的物理 Block，并增加引用计数。这种机制完美利用了内存池化和哈希索引，极大降低了长上下文和高并发场景下的显存开销。”  


-----  

![alt text](image-7.png)  
这张截图里的代码，是 vLLM V1 架构中调度器（Scheduler）和显存管理器（KVCacheManager）之间最核心的通信协议。  

1. KVCacheBlocks：调度器手里的“提货单”  
它的作用：代码注释里写了，这是 KVCacheManager 的分配结果，作为 Scheduler 和 Manager 之间的 interface（接口）。

C++ 视角翻译：你可以把它理解为 std::vector<std::shared_ptr<KVCacheBlock>>。

调度器（Scheduler）是个大忙人，它不管底层显存怎么分配。它只需要找 KVCacheManager 要一个“提货单”（KVCacheBlocks）。

拿到提货单后，调度器把单子发给底层的 GPU Worker 去执行计算。

里面的 KVCacheBlock 包含什么？

block_id：物理显存块的编号（相当于指针的地址偏移量，也就是物理页号）。

block_hash：这个块里装的数据的“指纹”（内容哈希）。  


2. BlockHashToBlockMap：前缀缓存的“共享账本”  
它的作用：这是 vLLM 极速推理的杀手锏——前缀缓存（Prefix Caching）的底层数据结构。

为什么需要它？
假设 100 个用户都用了同一段长达 2000 Token 的 System Prompt。如果没有这个 Map，vLLM 会在显存里存 100 份一样的 KV Cache，直接原地 OOM。

C++ 视角翻译：这就是一个巨大的 std::unordered_map<BlockHash, Block>（哈希表）。

当一段 Token 进来，vLLM 算出一个 block_hash。

去这个 Map 里一查：“哎？这个哈希值我之前见过！”

直接把现有物理块的引用计数（Reference Count）+1，大家一起共享这块显存。  

问：“vLLM 的前缀缓存（Prefix Caching）是怎么实现的？”  
“在 vLLM 的 V1 架构中，显存管理被抽象为 KVCacheBlocks。每个物理块不仅有 block_id，还有一个通过内容计算的 block_hash。
底层的 KVCacheManager 维护了一个 BlockHashToBlockMap 的全局哈希表。当新请求的 Token 序列到达时，系统会计算哈希并查表。如果命中相同的哈希（比如相同的系统提示词），系统不需要重新分配显存，也不需要重新计算 Prefill，而是直接复用已存在的物理块，并将引用计数加一。这极大地降低了长上下文和多并发场景下的显存开销与首字延迟（TTFT）。”  



### 智能指针回顾：  

1. 核心三剑客：所有权模型
指针类型	核心特性	C++ 底层行为	AI Infra 实战场景
unique_ptr	独占所有权	大小和裸指针一样（8字节），不能拷贝，只能 std::move 转移所有权。	网关中独占的 Socket 连接、独占的推理请求对象。
shared_ptr	共享所有权	包含两个指针（对象指针 + 控制块指针）。通过引用计数管理生命周期。	多个 Worker 线程共享同一份模型配置、共享同一个 Tokenizer。
weak_ptr	弱引用（观察者）	不增加引用计数，只观察对象是否存活（通过 .lock() 提升为 shared_ptr）。	解决循环引用，或者用作缓存（就像 vLLM 里的 Block 池）。  

2. 深挖过的经典机制
① 栈区与堆区的魔法（RAII）

智能指针本身（对象本身）分配在【栈区】。

当函数执行结束（弹栈）时，栈对象必定调用析构函数，从而自动释放它管理的【堆区】内存。

优势：无论函数是正常返回还是发生异常（栈展开），堆内存绝对不泄漏。

② 为什么极力推荐 make_unique 和 make_shared？

异常安全：防止 new 分配了内存，但在传给智能指针构造函数前抛出了异常导致泄漏。

性能优势（make_shared 绝杀）：传统的 shared_ptr<T>(new T) 需要分配两次堆内存（对象一次，控制块一次）。而 make_shared 在堆里一次性分配一大块连续内存，一半放控制块，一半放对象。这不仅省了一次 malloc，还因为内存连续，完美提升了 CPU 的 Cache 局部性。

③ make_shared 的致命缺点（高级面试点）

内存延迟释放：因为对象和控制块绑在一整块内存里。如果所有 shared_ptr 都销毁了（对象已经析构），但还有一个 weak_ptr 存活，整块内存都不能还给操作系统。必须等 weak_ptr 也死光。

④ 环状引用死锁

A 里面有个 shared_ptr 指向 B，B 里面有个 shared_ptr 指向 A。导致引用计数永远不可能归零。解决办法：把其中一边改成 weak_ptr。  



### Continuous Batching（连续批处理）  
![alt text](image-8.png)  

vLLM的调度器不是按批次调度的，而是按迭代（iteration）调度的。每个迭代（一次模型前向传播）完成后，立即检查：
 有没有请求完成了？→ 移出，释放 KV Cache block
 有没有新请求在排队？→ 加入，分配 block，开始 prefill
 正在跑的请求需要继续 decode 吗？→ 分配 token budget  


 传统方式： 同一批次的几个请求，等最慢的那个完成后，才能换批。  
 持续批处理机制： vLLM的调度器不是按批次调度的，而是按迭代（iteration）调度的。每个迭代（一次模型前向传播）完成后，立即检查：
 有没有请求完成了？→ 移出，释放 KV Cache block
 有没有新请求在排队？→ 加入，分配 block，开始 prefill
 正在跑的请求需要继续 decode 吗？→ 分配 token budge  


 ![alt text](image-9.png)  
 它揭示了 vLLM V1 架构中最核心、最颠覆性的设计哲学  
它把传统推理引擎里极其复杂的“预填充（Prefill）”和“解码（Decode）”两个阶段，极其优雅地统一成了一个简单的数学问题。  

1. 极简的调度哲学：消灭“两阶段”
以前（vLLM V0 等传统框架）：

调度器必须极其痛苦地判断：这个请求是 Prefill（吃算力），还是 Decode（吃显存带宽）？我要怎么把它们混在一起算（Chunked Prefill）才能不卡？

这种状态机极其复杂，代码庞大，Bug 极多。  


现在（vLLM V1）：

没有阶段之分！ 不管你是在跑 Prefill 还是 Decode，调度器眼里只看两个数字：

num_computed_tokens：已经算了多少（进度条）。
num_tokens_with_spec：总共需要算多少（目标）。
调度器的唯一工作：分配这一轮的算力预算（token_budget），让“已算”去追平“需算”。  

问：“vLLM V1 版本的调度器有什么核心亮点？”  
“V1 架构最惊艳的设计，在于它抛弃了传统框架对 Prefill 和 Decode 阶段的状态机区分。它将所有请求抽象为‘已计算 Token’和‘总需计算 Token’两个数值。调度器维护一个全局的 token_budget（计算预算），在每个循环中优先补齐运行中请求的差值，再分配新请求，并在显存不足时执行抢占。这种设计极度简化了调度逻辑，不仅完美支持了 Continuous Batching 和 Chunked Prefill，代码可维护性也呈指数级提升。本质上，这是用操作系统的‘时间片轮转’思维，重构了推理引擎的调度层。”  

### 问
它将所有请求抽象为‘已计算 Token’和‘总需计算 Token’两个数值。调度器维护一个全局的 token_budget（计算预算）
该怎么理解  
### 答
我们暂时抛开“大模型”、“Prefill”、“Decode”这些吓人的词，用一个你每天在 C++ 后端开发中都会遇到的场景——“生产者和消费者，以及处理器的任务队列”来理解。

这就好比你是项目主管（调度器），下面有一群程序员（GPU）。你手里有一本账本，你的工作就是疯狂地给他们派活。

📝 1. 两个数值：“已算”与“总算”
在以前的系统里，你（主管）要时刻盯着员工：“你现在是在读需求（Prefill），还是在写代码（Decode）？”这太累了。

现在，vLLM V1 的主管极其聪明，他只看两个数字：

总算 (num_tokens_with_spec)：这个任务总共需要生成多少个 Token（比如用户让它写一篇 500 字的文章）。

已算 (num_computed_tokens)：这个任务当前已经生成了多少个 Token（比如已经写了 100 个字）。

主管眼里根本没有“阶段”之分。他只有一个公式：缺口 = 总算 - 已算。

如果缺口很大（比如新来的请求，要算 500 个，已算 0 个），说明这是重活（Prefill）。

如果缺口很小（比如正在聊天的请求，每轮只需要算 1 个新字），说明这是轻活（Decode）。

无论是重活还是轻活，在主管眼里，统统都是“要填的坑”！

💰 2. 什么是全局的 token_budget（计算预算）？
这就是主管手里的资源配额。

假设你的 4090D 显卡，一秒钟只能做一次完整的“前向传播”（Forward Pass）。这一次计算，GPU 最多只能同时处理 2000 个 Token。
这 2000 个 Token 就是你的 token_budget。

你每调度一轮，这个预算就会被消耗。

🔄 3. 调度器是怎么跑起来的？（大循环推演）
现在，你的队列里有两个请求：

请求 A（刚进来）：总算 500，已算 0。缺口 = 500。

请求 B（聊到一半）：总算 100，已算 99。缺口 = 1。

主管手里拿着 2000 的预算，开始循环：

先看正在运行的请求：

看 A：缺 500 个 Token？行，从预算里划掉 500，分给 A。预算还剩 1500。A 的“已算”立刻变成 500（A 结束了）。

看 B：缺 1 个 Token？行，从预算里划掉 1，分给 B。预算还剩 1499。

再看新来的请求：

把剩下的 1499 预算，分给队列里新进来的请求。

预算耗尽：

预算降到 0 了（或者这一轮分配的差不多了），主管大喊一声：“停！把这些分配好的任务（A 的 500 个，B 的 1 个，新请求的 1499 个），全部打包成一个大 Batch，扔给 GPU 去算！”

💡 为什么说这种抽象“极其伟大”？
星辰大海，你在写 C++ 高并发网关时，最怕什么？最怕状态机太复杂。

以前 vLLM 的调度器，里面全是 if (is_prefill) {...} else if (is_decode) {...}。把 Prefill（大块数据矩阵乘）和 Decode（单 Token 生成）混在一起算，逻辑极其容易出 Bug。

现在，不管你是多大的坑，我都用预算去填：

遇到大坑（Prefill），我可能一次性划给它 1000 个预算的额度（Chunked Prefill）。

遇到小坑（Decode），我就划给它 1 个额度。

只要预算没花完，大家就一起被塞进 GPU 的 Batch 里算。GPU 的流水线被填得满满当当，利用率拉满。

一句话总结：
调度器就像是一个极其冷酷的填坑机器。它手里拿着有限的“填坑额度（token_budget）”，看着所有任务的“进度条差额（总算 - 已算）”，谁缺得多就给谁多分点，直到额度耗尽，打包给 GPU 去执行。

这就是最纯粹的系统工程之美：把复杂的状态机，降维成了简单的加减法与预算分配！  


### -------------
![alt text](image-10.png)  

![alt text](image-11.png)  


### 问  
Chunked Prefill（分块预填充）  解释下  

### 答  
vLLM 引入了 Chunked Prefill 机制。它打破了传统框架一次性算完整个 Prompt 的做法，将长上下文拆分成多个 Token Chunk。在调度时，调度器绝对优先保证所有 Decode 请求各分配 1 个 Token 的预算，然后将剩余的预算用于分批处理 Prefill Chunk。
这种设计将 Prefill 从‘同步阻塞大任务’变成了‘时间片轮转任务’，有效消除了长 Prompt 带来的长尾延迟（TTFT 抖动），并且平滑了显存峰值，极大提升了系统的并发稳定性和吞吐量。  


### ------  
![alt text](image-12.png)  
第一部分：V1 架构为什么非要搞“多进程”？
你看图里的文字：“V1 采用多进程设计”。这是 V1 架构脱胎换骨的根本。以前（V0 版本）主要是在一个进程里用多线程跑，现在拆成了三个独立的进程：

API Server（前台接待）：

基于 FastAPI + uvicorn，处理外面的 HTTP 请求（就是你刚才敲 curl 的那一层）。

为什么独立？ 因为网络 I/O 经常阻塞，而且 Python 的 FastAPI 处理高并发请求需要消耗 CPU 资源。把它独立出来，就不会影响后端的推理。

Engine Core（调度中心/大脑）：

独立的一个进程。里面装着 Scheduler（我们前面聊的分配 token_budget 的大总管）。

为什么独立？ 它负责维护等待队列、计算 KV Cache 块、分配 Token 预算。这些逻辑非常复杂，如果和 API Server 混在一起，会被 HTTP 请求拖垮。

GPU Workers（车间苦力）：

每个 GPU 对应一个独立进程！

里面跑着 GPUModelRunner，负责真正的 CUDA 前向传播、CUDA Graph 加速和采样（Sampling）。

为什么必须独立且一卡一进程？ 这是核心！Python 有臭名昭著的 GIL（全局解释器锁），多线程根本没法并行跑 CPU 密集型任务；而且 CUDA 上下文管理极其挑剔，一个进程死绑一张卡，最稳定，性能最高。


第二部分：ZMQ 是什么？为什么用它搞进程间通信（IPC）？
你问得太好了：“Linux 有管道、共享内存，为什么要用 ZMQ？”

因为传统的 IPC 满足不了 vLLM 的需求。

管道（Pipe）：只能一对一，且容量有限，容易堵塞。

共享内存（shm）：虽然快，但要自己写极其复杂的同步锁（这很容易写出死锁）。

普通的 Socket（TCP/Unix Domain）：延迟太高，还要自己处理粘包、断包。

ZMQ（ZeroMQ）的降维打击：
它虽然叫“消息队列”，但它不是像 Kafka 那样的中间件服务器。它是一个嵌入在代码里的、极度轻量级的网络通信库。

C++ 底层实现：ZMQ 底层是用 C++ 写的，无锁队列、零拷贝、异步 I/O，性能极其残暴。

屏蔽底层细节：它封装了极其高级的通信模式：

REQ/REP（请求/响应）

PUB/SUB（发布/订阅）

PUSH/PULL（流水线分发）

在 vLLM 里是怎么用的？

API Server -> Engine Core：API Server 通过 ZMQ 把用户的请求打包，推（Push）给 Engine Core。

Engine Core -> GPU Workers：大总管通过 ZMQ 给每一张卡发指令：“这一轮，卡1 算这几条 Prompt，卡2 算那几条”。

结果回传：GPU 算完生成的新 Token，再通过 ZMQ 推回给 Engine Core，最后传回给 API Server 吐给客户端。

总结：对你（C++ / AI Infra）的震撼启发
控制面与数据面分离：API 和调度（控制面）不干重活，GPU（数据面）只管算。这是现代高并发系统设计的黄金法则。

多进程架构是绕过 Python GIL 的唯一解：Python 写调度逻辑再厉害，一旦要极速运转，必须把 GPU 运算拆到独立进程。ZMQ 就是连接这些进程的高速神经索。  

“vLLM 底层架构是什么样的？”  
“vLLM V1 采用了彻底解耦的多进程架构。前端 API Server、中间 Engine Core（调度）、后端 GPU Workers 完全分离。为了保证进程间高并发、低延迟的通信，底层采用了基于 C++ 实现的 ZeroMQ（ZMQ）框架。这种架构不仅绕过了 Python 的 GIL 限制，还实现了算力调度的极致稳定。”  



### 问  
之前还介绍过v1和v0的哪些差异  
### 答  
V0 与 V1 的核心差异全览
对比维度	V0 架构（传统版，你装的 0.5.4）	V1 架构（未来主流，手册基准）
调度器（Scheduler）	显式区分 Prefill 和 Decode 阶段，状态机极其复杂，代码庞大。	极简抽象：只看 已计算 Token 和 需计算 Token，用 token_budget 一视同仁地分配。
进程模型	偏向多线程，容易被 Python 的 GIL（全局解释器锁）卡脖子。	纯多进程架构：API Server、Engine Core、GPU Workers 完全独立。
进程间通信	主要靠 Python 原生的多进程通信。	引入 ZMQ（ZeroMQ）：用 C++ 底层的高性能消息库，实现极低延迟、无锁化的数据流转。
Chunked Prefill	后期通过硬编码/复杂逻辑打补丁加上去的。	原生融合：因为只有 token_budget 概念，分块预填充天然支持，平滑混批。
显存/前缀缓存	块管理逻辑相对糅合。	引入了清晰解耦的 BlockHashToBlockMap，Prefix Caching（前缀缓存）的命中效率和共享能力极强。
吞吐量与延迟	表现优秀。	全面碾压 V0，尤其在高并发、长上下文混合场景下，吞吐量显著提升，尾延迟极度平滑。  
![alt text](image-13.png)  

重温几个最致命的改变
1. 从“多线程”走向“彻底多进程 + ZMQ”
你之前跑代码时觉得 vLLM 很稳，是因为 V0 在多线程下还能勉强撑住。但在 V1 里，因为 Python 的 GIL 限制，大模型推理这种重 CPU 调度的活，多线程会互相卡死。
V1 直接把“前台接待（API）”、“大总管（Engine Core）”和“车间工人（GPU Workers）”拆成了完全独立的进程，中间用 ZMQ 传递消息。这就好比把一家单打独斗的作坊，变成了流水线工厂，彻底释放了硬件的并发能力。

2. 调度哲学的降维打击（消除 Prefill/Decode 状态机）
这是 V1 最牛的设计（咱们刚刚聊过）。

V0 的代码里：到处是 if is_prefill 和 else if is_decode，逻辑极其绕。

V1 的代码里：万物皆可 Token。只要你缺 Token，我就从预算里拨给你。这种数学抽象，让代码量暴跌，Bug 率骤降。

3. Prefix Caching（前缀缓存）的威力被彻底释放
V1 引入了更清晰的 BlockHashToBlockMap 和 KVCacheBlocks 数据结构。当 100 个用户用同一个系统提示词（System Prompt）时，V1 可以在底层把这 100 个请求的物理 Block 引用计数瞬间加满，共享同一份显存。这在 V0 里实现起来要别扭得多。  


### ----------------------------------------------
### 多头自注意力机制回顾  
第一层：什么是“多头”？（物理拆解）
假设模型的隐藏层维度是 4096，有 32 个头。

在底层 C++ 的 Tensor 里，这 4096 维的向量并不会直接拿去做一次巨大的计算，而是被平均切分成了 32 份，每份 128 维（4096 ÷ 32 = 128）。

头 1：拿走前 128 个数字。

头 2：拿走第 129 到 256 个数字。

……以此类推。

每个头都有自己的“专属加工厂”：
当输入同一个词（比如“苹果”）时，这 128 维的数据，会乘上 3 个不同的权重矩阵（
W
Q
,
W
K
,
W
V
W 
Q
 ,W 
K
 ,W 
V
 ），生成头 1 专属的 Q、K、V。
注意：Q、K、V 是三个不同的向量，不要混淆。

🎭 第二层：为什么搞这么多头？（视角与语义）
这是上次咱们用“C++ 代码审查”打的比方，非常经典：

虽然这 32 个头看的都是同一个词（“苹果”），但因为它们的权重矩阵不同，它们戴的“滤镜”不同。

头 1（语法专家）：提取出“苹果”是个名词，可以做主语。

头 2（语义专家）：结合上下文，发现这是“苹果公司”，不是水果。

头 3（情感专家）：发现这句话里的“苹果”带有某种负面情绪。

这 32 个专家各自在 128 维的小房间里算完后，把结果拼在一起（Concat），又变回了一个 4096 维的超级大向量，传给下一层。

这就是 “多视角提取特征”。

💾 第三层：Infra 视角的“灾难”——KV Cache 爆炸
这是你作为 AI Infra 工程师最需要记住的！

既然有 32 个头，每个头都生成了自己的 K 和 V。那么在推理的 Decode 阶段（每吐一个新字），这 32 个头的 K 和 V 全都要被存进显存里！

这就是我们上一轮算过的显存公式：

单个 Token 的 KV Cache 大小 = 2 (K和V) × 层数 (如32层) × 头数 (如32头) × 每个头的维度 (128) × 字节数 (FP16为2)
算下来，仅仅一个 Token，就要吃掉 512 KB 的显存！

如果一个用户聊了 4000 句话，10 个用户并发，显存瞬间被吃爆。

⚔️ 第四层：如何拯救显存？（MHA vs MQA vs GQA）
为了给多头机制擦屁股，业界搞出了三种演进架构：

MHA（标准多头）：32 个头，各存各的 K 和 V。最吃显存，精度最高。

MQA（多查询）：极度省钱。32 个 Q 都留着，但所有的头共享 1 份 K 和 V。KV Cache 缩小到原来的 1/32。但模型会变傻，因为多视角的特征被强行压成 1 个。

GQA（分组查询，目前主流）：完美折中。把 32 个头分成 8 组（每组 4 个头），组内共享 1 份 K 和 V。KV Cache 缩减到原来的 1/4。既保住了多视角的智商，又大幅节省了显存。

💻 第五层：底层硬件的极速并行
在 GPU 里，这 32 个头绝对不是串行算的（不是头1算完再算头2）。

GPU 的 SIMD（单指令多数据流）架构，会把 32 个头直接扔进成千上万个 CUDA 核心里，一口气并行算完。

这就是为什么你在 vLLM 的底层 C++ 源码里，经常看到针对 Attention 的矩阵乘（GEMM）优化，甚至用到了 FlashAttention。它们都是为了把这 32 个头的内存读取和计算，压榨到物理极限。

🎯 绝杀话术（直接背这段）
“多头自注意力机制是将模型的隐藏层维度切分为多个子空间（头），每个头拥有独立的 Q、K、V 权重矩阵，从而让模型能从多个不同的语义维度并行提取特征。
作为 Infra 工程师，我非常关注多头在推理阶段的代价。多头的存在是导致 KV Cache 显存爆炸的根本原因。因此，在实际部署中，我们会根据业务精度要求，采用 GQA 甚至 MQA 架构来缩减 KV 头数；同时结合 vLLM 的 PagedAttention 显存分块技术，以及 FlashAttention 算子，来压平多头的访存开销，实现高并发吞吐。”  


### ------------------------------------------
### HuggingFace 介绍  
因为在 AI 领域，一个“大模型”从来都不是一个单独的文件，而是一个完整的、高度标准化的“工程目录”。

HuggingFace 最伟大的地方，不仅是提供了网盘（Hub），更是因为它制定了整个 AI 行业的“打包标准”。你刚才 vllm serve facebook/opt-125m 能够一行命令跑通，就是因为 vLLM 按照这套标准，自动去目录里读取了对应的文件。

我们用 C++ 老兵最熟悉的“头文件 + 源文件 + 动态库”的视角，把这些文件彻底拆解开：

1. config.json：架构图纸（相当于 .h 头文件）
当你写 C++ 时，头文件规定了 struct 里有多少个成员、每个成员是什么类型。没有头文件，编译器根本不知道怎么给对象分配内存。

config.json 就是这个模型的头文件。它里面写了非常硬核的物理参数：

num_hidden_layers：模型有多少层？（决定了 KV Cache 的层数维度）

hidden_size：隐藏维度是多少？（比如 4096）

num_attention_heads：有多少个注意力头？（决定了多头机制怎么切分）

👉 Infra 视角的致命性：你还记得我们算 vLLM 那个 0.5625 MB 的 Block 大小吗？公式里用的“层数”和“维度”，全都是从这个文件里读出来的。如果这个文件写错了，vLLM 算出来的显存块就是错的，一跑就 OOM 崩溃。

2. tokenizer.json / tokenizer_config.json：翻译官（相当于“编码解码协议”）
大模型根本不认识人类文字。你输入 "Hello"，模型只认识数字 [15496]。

tokenizer.json 里存的是词表（Vocabulary）和分词规则（比如 BPE 算法）。

它负责把文本切成 Token，转成数字喂给 GPU；等 GPU 生成数字后，它再负责把数字翻译回人类文字。

👉 Infra 视角的致命性：高并发推理时，Tokenizer 是跑在 CPU 上的。如果词表太大、分词算法写得烂，CPU 处理文本的时间比 GPU 算矩阵的时间还长，GPU 就会“饿死”（即所谓的 CPU 瓶颈）。

3. .safetensors：模型本体的血肉（相当于编译好的 .so 动态库）
这就是模型几百亿个参数（浮点数）真正存放的地方。
为什么不用以前常见的 .bin（PyTorch 格式），而要用 .safetensors？

安全：.bin 底层用的是 Python 的 pickle 序列化，黑客可以在里面藏恶意代码，你一加载就中招。.safetensors 是纯静态数据，只有张量，绝对安全。

极速加载（Infra 必考）：.safetensors 支持零拷贝（Zero-Copy）内存映射（mmap）。vLLM 加载它时，不需要把几百 GB 的数据先读进 CPU 内存再拷到显存，而是直接利用操作系统的虚拟内存机制，瞬间完成加载。

🚀 总结：HuggingFace 的本质是什么？
假设你买了一套宜家家具（大模型）：

.safetensors 是那一堆木板和螺丝（真实材料）。

config.json 是组装说明书（告诉你组装成多高多宽）。

tokenizer.json 是标签贴纸（告诉你怎么识别这个家具的各个部件）。

HuggingFace 就是那个制定了“所有家具必须按这个标准打包”的行业协会。

如果没有这套标准（以前大家各搞各的格式），vLLM 就要为每一个模型写不同的加载代码，那简直是地狱。


“HuggingFace 不仅是一个模型托管仓库，它更定义了大模型领域的标准文件规范。作为 AI Infra 工程师，我不仅会下载模型，更深知其底层结构：config.json 决定了模型的网络拓扑（直接影响 vLLM 的 KV Cache 分配算法）；tokenizer.json 决定了 CPU 端的文本预处理效率；而 .safetensors 则利用其内存映射特性，实现了模型权重的极速、安全加载。只有彻底理解这些，才能在部署时排查诸如‘因 config 配置错乱导致的 OOM’或‘因 tokenizer 版本不匹配导致的乱码’等疑难杂症。”  


###  和刚刚配置文件结合起来介绍下  
![alt text](image-14.png)  


我们用 C++ 的系统底层视角，把你刚才发的这 11 行 Python 代码，和 HuggingFace 的三大核心文件（config.json、tokenizer.json、.safetensors）彻底串联起来。

这 11 行代码，就是一次完整的“从磁盘文件到显存计算”的物理跨越。

🎬 第 1 幕：llm = LLM(model="Qwen/Qwen2.5-1.5B-Instruct")
这句看似轻描淡写的代码，在底层引发了一场“地震”。它究竟怎么用到配置文件的？

找蓝图 (config.json)：

vLLM 拿到这个字符串路径，第一件事就是去下载（或读取）文件夹里的 config.json。

vLLM 解析里面的 JSON，拿到 num_hidden_layers（层数）、hidden_size（维度）。然后它才会心算一笔账：“哦，原来是 1.5B 的模型，我知道该切多少个 Block，该怎么初始化显存池了。”（这就是我们算 0.5625MB 的前置条件）。

拉货物 (.safetensors)：

接着，vLLM 找到那堆 .safetensors 文件。如果文件很大，它会用 零拷贝（mmap） 技术，把几百亿个参数直接从硬盘“映射”进 GPU 显存，极其暴力且迅速。

造零件 (tokenizer.json)：

同时，vLLM 在后台默默加载 tokenizer.json，准备好词表和分词算法。

💡 一句话：这行代码执行完，你的 GPU 显存里已经躺好了一个几十 GB 的庞大矩阵，以及一堆空荡荡的 Block 池，随时准备计算。

🎬 第 2 幕：sampling_params = SamplingParams(...)
这一行纯粹是定义策略。它不会触发配置文件。
它相当于你在 C++ 里定义了一个配置结构体：

cpp
struct SamplingConfig {
    float temperature = 0.7f;
    float top_p = 0.9f;
    int max_tokens = 128;
};
这个结构体决定了，等下 GPU 算完概率分布后，底层 C++ 代码是直接选概率最大的，还是用轮盘赌（随机采样）。

🎬 第 3 幕：outputs = llm.generate(["什么是大语言模型？"], sampling_params)
这是真正扣动扳机的一步，三大配置文件在这里疯狂联动！

翻译官发力 (tokenizer.json)：

你的中文字符串 "什么是大语言模型？"，在你的电脑（CPU）上，被 tokenizer.json 里的规则瞬间切成了一堆数字：[108, 5543, 9921...]。

这堆数字被送进了 GPU。

计算流水线启动 (根据 config.json 的架构)：

GPU 内部按照 config.json 里规定的“头数”、“层数”，开始疯狂做矩阵乘法。

第一轮算完，吐出了第一个数字（比如 912）。

采样器介入 (SamplingParams)：

此时，GPU 输出了几万个词的概率（Logits）。底层的 C++ 采样器拿着你的 temperature=0.7 和 top_p=0.9 规则，去这里面挑选一个最合适的数字。

循环生成，直到停止：

不断重复，直到生成的数字长度达到了你设置的 max_tokens=128（触发了停止条件），或者遇到了表示结束的特殊 Token。

🎬 第 4 幕：print(f"Generated: ...")
反序列化（Detokenize）：GPU 吐出来的是一个包含 128 个数字的数组 [912, 45, 334...]。

这个时候，tokenizer.json 再次出场，像查字典一样，把这 128 个数字翻译成人类看得懂的汉字或英文，然后打印到屏幕上。

💻 给 C++ 老兵的终极系统视角总结
如果你把这段 Python 代码用 C++ 伪代码翻译，它其实就是：

cpp
// 1. 构造网络结构（依赖 config.json）
Tensor model = LoadSafetensors("qwen.safetensors", ReadJson("config.json"));

// 2. 初始化分词器（依赖 tokenizer.json）
Tokenizer tokenizer = LoadTokenizer("tokenizer.json");

// 3. 文本转数字
vector<int> input_ids = tokenizer.encode("什么是大语言模型？");

// 4. 调用底层推理引擎疯狂算矩阵
vector<int> output_ids = model.forward(input_ids, SamplingParams{0.7, 0.9, 128});

// 5. 数字转文本
string result = tokenizer.decode(output_ids);

“在使用 vLLM 部署时，我不仅会调用 LLM 接口，我更清楚其底层的加载链路。当执行模型初始化时，vLLM 会解析 config.json 来预分配 KV Cache 显存池，并通过 mmap 极速加载 .safetensors 权重。在调用 generate 时，CPU 端首先通过 tokenizer.json 将文本转换为 Token ID 张量，送入 GPU 执行计算。生成阶段则通过 SamplingParams 控制底层 Logits 的截断与采样策略。理解这套配置与代码的映射关系，是排查模型加载 OOM 或生成乱码等底层故障的关键。”   


模型决定了它“最多能写多长”，而 max_tokens 决定了你这次“只想让它写多长”。  





### ------------------------------------
### 离线推理  
"离线推理"就是用脚本直接调用模型生成文本，不需要启动服务器。适合批量处理、脚本自动化、效果验证等场景。  

 LLM(model=...)：加载模型到 GPU。默认使用 90% 显存（gpu_memory_utilization=0.9）。如果 GPU
上还有别的程序，会报 OOM。
 SamplingParams(...)：控制生成行为。temperature=0.7 让输出有一定随机性但不混乱。
 llm.generate(...)：批量推理。注意输入是一个列表，可以同时传多条 prompt。
 output.outputs[0].text：每个 prompt 的输出可能有多个（n > 1 时），默认 n=1，所以取 [0]  

 从 HuggingFace vs ModelScope 加载模型  
 默认 HuggingFace
llm = LLM(model="Qwen/Qwen2.5-7B-Instruct")  
模型会从 HuggingFace Hub 下载，缓存到 ~/.cache/huggingface/hub/  
使用 ModelScope（国内推荐）
import os
os.environ["VLLM_USE_MODELSCOPE"] = "True"
llm = LLM(model="Qwen/Qwen2.5-7B-Instruct")
会从 ModelScope 下载，国内速度快很多
本地模型路径
llm = LLM(model="/data/models/Qwen2.5-7B-Instruct")
直接从本地目录加载，不联网
本地路径下需要包含完整的 HuggingFace 模型文件：config.json、tokenizer.json、*.safetensors 等  



## -----------------------------  
### 在线服务：OpenAI 兼容 API 服务器  
离线推理适合批量处理，但如果你要让其他应用调用模型，就需要把模型跑成服务。vLLM 内置了 OpenAI 兼容的 API服务器，零配置迁移  


### 问  
加载千文模型，为什么设计到OPENAI呢
### 答  
1. 为什么会有“OpenAI 兼容”？（接口的标准之战）
在 AI 刚爆发的早期，各家大模型（OpenAI、Claude、文心一言、Qwen）都有自己的一套接口规范。
你写一个应用，如果要换模型，对不起，前端代码、请求结构全得重写，极其痛苦。

但是，因为 OpenAI 实在太火了，全世界几乎所有的 AI 应用框架（LangChain、LlamaIndex、甚至你们公司自己写的前端），底层全都是按照 OpenAI 的格式写的。

vLLM 作为顶级的推理引擎，为了让大家“零代码迁移”，直接做了一个惊天动地的决定：不管我底层跑的是 Qwen、Llama 还是 DeepSeek，我在网络接口这层“穿上一件 OpenAI 的外套”。

💻 2. C++ 视角的“多态”与“接口隔离”
如果你在 C++ 里设计这个系统，这就是一个经典的面向接口编程（Interface Segregation）。

cpp
// 行业标准接口（OpenAI 定义的纯虚函数）
class IOpenAIApi {
public:
    virtual json chat_completions(json request) = 0;
};

// vLLM 底层真实干活的引擎（运行 Qwen 模型）
class VllmEngine {
    void qwen_forward_pass() { /* 真正的 CUDA 矩阵计算 */ }
};

// vLLM 的 API 包装层（适配器模式）
class VllmServer : public IOpenAIApi {
private:
    VllmEngine engine;
public:
    json chat_completions(json request) override {
        // 1. 解析来自前端的 OpenAI 格式请求
        // 2. 把数据喂给 Qwen 引擎
        // 3. 再把结果包装成 OpenAI 的 JSON 格式返回
    }
};
你看，底层的 Qwen 模型根本不知道什么是 OpenAI，它只管算它的矩阵乘法。 是 vLLM 的 Web 层（FastAPI）拦截了请求，做了个“翻译”。

🚀 3. 这给你（AI Infra 工程师）带来了什么红利？
红利大破天了！

代码无需修改：你以前用 OpenAI 官方 SDK 写的 Python/Java 代码，现在只需要把 base_url 从 api.openai.com 改成你服务器的 IP（比如 http://127.0.0.1:8000），代码就能直接跑通 Qwen。

生态无缝衔接：你可以用任何支持 OpenAI 的第三方客户端（比如 NextChat、LobeChat）来连接你本地部署的 Qwen。它们以为自己在和 OpenAI 聊天，其实数据全在你自己的 4090D 里跑。

💡 另外，顺便解答一下截图里高亮的 Qwen/
代码里写的是 Qwen/Qwen2.5-7B-Instruct，前面那个高亮的 Qwen/ 是 HuggingFace 或 ModelScope 平台上的“组织名称”（Organization/User）。
这就像 GitHub 上的 torch/torch 或者 facebook/opt-125m。它告诉 vLLM：“去阿里的官方主页下，找 Qwen2.5-7B 这个模型。”


“vLLM 提供 OpenAI 兼容的 API 是极其高明的工程决策。这本质上是适配器模式（Adapter Pattern）的应用。无论底层推理引擎运行的是哪种架构的开源模型（如 Qwen、Llama），只要对外暴露标准的 /v1/chat/completions 接口并保持 JSON 结构一致，就能无缝接入现有的庞大 AI 应用生态。作为 Infra 工程师，这极大降低了企业的模型迁移和私有化部署成本。”  


###  回顾一下适配器模式
1. 核心思想：转换插头
一句话概括：将一个类的接口，转换成客户期望的另一个接口。适配器让原本接口不兼容的类可以合作无间。

生活比喻：你拿着国标三孔插头，去欧洲旅行，墙上只有双圆孔插座。你买了个转换插头（适配器），问题解决。

C++ 视角：客户端手里只有一个 Target* 类型的指针，但你想让它去调用一个完全没有继承 Target 的 Adaptee 类的方法。你需要中间夹一个 Adapter 类，同时继承（或组合）两者。

💻 2. C++ 代码还原（两种实现方式）
方式一：对象适配器（组合，强烈推荐）
利用组合，把旧对象塞进新对象里。

cpp
// 1. 目标接口（客户期望的，比如 OpenAI 的 API 规范）
class ITarget {
public:
    virtual void request(const std::string& json) = 0;
    virtual ~ITarget() = default;
};

// 2. 被适配者（现有的，比如 Qwen 的底层推理接口）
class Adaptee {
public:
    void qwen_native_infer(const std::string& raw_prompt) {
        std::cout << "Qwen 引擎执行原生推理: " << raw_prompt << std::endl;
    }
};

// 3. 适配器（vLLM 的 API Server 层）
class Adapter : public ITarget {
private:
    Adaptee* adaptee; // 组合，持有旧接口的指针
public:
    Adapter(Adaptee* a) : adaptee(a) {}

    void request(const std::string& json) override {
        // 核心动作：把外部的 JSON 解析成 Qwen 认识的 raw_prompt
        std::string parsed_prompt = "从 JSON 解析出的 Prompt";
        adaptee->qwen_native_infer(parsed_prompt);
    }
};  



3. 适配器模式在 AI Infra 中的神级应用
刚才我们聊的 vLLM，就是最完美的对象适配器案例。

角色	在 vLLM 中的对应物
Client（客户端）	你平时用的 LangChain、NextChat、或者你手写的 Python 脚本。它们只认 http://localhost:8000/v1/chat/completions。
Target（目标接口）	你刚才写的 curl 命令，发过去的标准 OpenAI JSON 格式。
Adaptee（被适配者）	vLLM 底层运行的 Qwen 原生推理引擎（C++/CUDA 写的调度器和算子）。
Adapter（适配器）	vLLM 的 FastAPI Web Server 层。它拦截 HTTP 请求，解析 JSON，转换成 Qwen 需要的 Token 流，算完后再打包成 OpenAI 的格式返回。
这就是为什么你能“零代码迁移”。 前端应用根本不知道背后是 Qwen 还是 Llama，它只对着适配器发号施令。  


问：“你在实际开发中怎么理解适配器模式？”

你可以这么答（带着 AI 时代的高级视野）：

“适配器模式的核心是接口转换，用来解耦和复用不兼容的代码。在传统 C++ 开发中，我常用对象适配器（组合）来封装旧版动态库。
在 AI Infra 领域，最经典的例子就是 vLLM 暴露 OpenAI 兼容 API。vLLM 的底层是各种异构的开源模型（Qwen、Llama），而前端生态全是基于 OpenAI 的接口规范。vLLM 在中间做了一层 API 适配器，屏蔽了底层模型的差异，实现了零代码迁移。这极大地降低了企业的私有化部署成本，也体现了‘面向接口编程’的架构之美。”  


### 方式一，使用的时候怎么用呢  

完整代码演示：客户端怎么调用？
cpp
#include <iostream>
#include <string>

// ==========================================
// 1. Target：客户期望的接口（比如 OpenAI 标准）
// ==========================================
class ITarget {
public:
    virtual void request(const std::string& json) = 0;
    virtual ~ITarget() = default;
};

// ==========================================
// 2. Adaptee：现有的老接口（比如底层的 Qwen 引擎）
// ==========================================
class Adaptee {
public:
    // 注意：参数类型和 Target 完全不一样，只认 raw string
    void qwen_native_infer(const std::string& raw_prompt) {
        std::cout << "[底层 Qwen 引擎执行] 接收到原生提示词: " << raw_prompt << std::endl;
        // 这里会进行疯狂的 CUDA 矩阵计算...
    }
};

// ==========================================
// 3. Adapter：适配器（vLLM 的 API 包装层）
// ==========================================
class Adapter : public ITarget {
private:
    Adaptee* adaptee; // 核心：组合了老接口的对象指针

public:
    // 构造时，把现有的老对象“塞”进来
    Adapter(Adaptee* a) : adaptee(a) {}

    // 实现 Target 的接口
    void request(const std::string& json) override {
        std::cout << "[适配器] 收到前端 OpenAI 格式 JSON: " << json << std::endl;
        
        // 核心动作：解析 JSON，转换为老接口认识的格式
        std::string parsed_prompt = "从 JSON 里提取的文本：'什么是大模型？'";
        
        // 委托给老接口去干活
        adaptee->qwen_native_infer(parsed_prompt);
    }
};

// ==========================================
// 4. Client：客户端（你的业务代码/前端）
// ==========================================
int main() {
    // 步骤 A：先把底层的干活工具准备好（实例化底层引擎）
    Adaptee* myQwenEngine = new Adaptee();

    // 步骤 B：把工具装进适配器里（注入依赖）
    // 这里，Client 拿到的是一个 ITarget* 类型的指针！
    ITarget* apiServer = new Adapter(myQwenEngine);

    // 步骤 C：Client 只和 ITarget 接口打交道，完全不知道 Adaptee 的存在
    // 发送标准的 OpenAI JSON 格式
    std::string openai_json = R"({"model": "qwen", "messages": [{"role": "user", "content": "什么是大模型？"}]})";
    
    // 就像你敲 curl 一样，直接发起调用
    apiServer->request(openai_json);

    delete apiServer;
    delete myQwenEngine;
    return 0;
}
🔍 客户端（Client）到底是怎么用的？
你仔细看 main 函数里步骤 B 和步骤 C：

面向接口编程：ITarget* apiServer 是一个基类指针。你的业务代码（Client）绝对不要去 #include 或依赖 Adaptee 的头文件。

屏蔽差异：客户端只管调 apiServer->request(json)。它以为自己在跟一个标准系统对接，完全不知道底下那个 Adaptee 存在。

运行时的多态绑定：当 request 被调用时，C++ 的虚函数机制（vtable）会跳转到 Adapter::request，然后 Adapter 内部再去调用 adaptee->qwen_native_infer。

🚀 这在 AI Infra（vLLM）里到底对应什么？
你在 vLLM 源码里看到的其实是一模一样的逻辑（虽然它是 Python 写的，但设计模式是通用的）：

Client（你）：用 Python 写了个脚本，调用了 requests.post("http://localhost:8000/v1/chat/completions", json={...})。

Target（OpenAI 规范）：那个接收 POST 请求的 FastAPI 路由函数。

Adaptee（Qwen 引擎）：底层的 AsyncLLMEngine，它只接受 input_ids（数字数组），根本看不懂 JSON。

Adapter（vLLM 的 Server 层）：

vLLM 专门写了一个 OpenAIServingChat 类。

当你的 HTTP 请求进来，它先接收 JSON，然后自己内部一顿操作（调用 Tokenizer 把文本转成数字），然后调 AsyncLLMEngine.generate(input_ids)。

等底层吐出数字了，它再包一层壳，变成 OpenAI 的 JSON 扔给你。

总结：方式一（对象适配器）的“使用”，就是把老工具塞进新包装里。你的业务代码永远只拿新包装（Target 指针）去调，底层不管你换什么模型（Qwen 换 DeepSeek），只要塞进这个包装里，前端代码一行都不用改！  




## ---------------------------------  

![alt text](image-15.png)  
## 问
这里的curl使用的是get还是post，为什么不用声明  
## 答  
个命令使用的是 POST，之所以没有显式声明（没写 -X POST），是因为 curl 底层做了一个隐式转换的魔法。

🪄 1. 为什么不声明也是 POST？
截图中这一行是核心：
-d '{"model": "..."}'

在 curl 的设计逻辑里，有一个约定俗成的规矩：只要你使用了 -d（或者 --data、--data-binary）这个参数，curl 就会默认把 HTTP 请求方法切换为 POST。

因为 -d 的英文全称是 data，意思就是“我要向服务器提交数据”。在 HTTP 协议里，提交数据用 POST 是最标准的做法。curl 为了让你少敲几个字，把这一步自动化了。

💻 2. 底层发生了什么？
当你敲下这行命令时，curl 在底层悄悄干了这几件事：

创建一个 HTTP 请求。

看到你写了 -d，默默把请求行的方法改成了 POST /v1/completions。

把你单引号里的那坨 JSON 文本，直接塞进了 HTTP 的 Body（报文正文） 里。

因为你不写 -X POST，它还会默认加一个 Content-Type: application/x-www-form-urlencoded 请求头。但截图中你用 -H 强行覆盖成了 application/json，这是非常标准的做法。

如果你手贱加上了 -X GET 会怎样？
如果写成 curl -X GET ... -d '{"prompt":"..."}'，curl 依然会把 JSON 塞进 Body，但请求行会变成 GET /v1/completions。此时，很多现代的服务器（包括 vLLM 的 FastAPI）会直接给你返回 400 Bad Request，因为标准规定 GET 请求不应该带 Body。  


“在使用 curl 测试 vLLM 接口时，虽然省略了 -X POST，但由于使用了 -d 参数，curl 会自动将其构造为 POST 请求，并将 JSON 数据放入 HTTP Body 中。在 AI 推理场景下，由于 Prompt 长度通常超过 GET 请求的 URL 限制，且推理操作会消耗 GPU 算力并影响服务器状态（非幂等），因此必须使用 POST 方法。在编写自动化测试脚本时，为了语义严谨，我通常会显式声明 -X POST 并配合 -H 指定 JSON 格式。”  


### 问  
![alt text](image-16.png)  
多轮对话还得专门这么搞吗。不能发一个再发一个吗  
### 答  
：确实必须这么搞，绝对不能只发当前这一句。如果不带历史记录，大模型会瞬间“失忆”。  
 1. 为什么不能“发一个再发一个”？
大模型本身是个“无状态”的纯数学函数。你发一句 "那写文件呢？" 过去，如果没有前面的历史，模型看到的就只有这 6 个字。它根本不知道你在问什么（是写代码文件？还是写 txt 文件？）。

HTTP 也是无状态的。你调一次 vLLM 的 /v1/chat/completions，底层的 TCP 甚至可能是一次全新的连接。服务器处理完你的请求，立刻就释放了显存，不会在后台偷偷给你建一个“聊天室”帮你存历史。

🧠 2. 为什么你在网页版（如 ChatGPT、Kimi）不用这么做？
因为网页前端（或者浏览器）在替你负重前行。
你看截图里的代码，其实就是网页前端在后台偷偷干的事情。网页端每次你发消息，前端都会把你的这句话，和之前的聊天记录拼成一个大数组，悄悄发给服务器。服务器算完返回，前端再把 AI 的回答存进本地内存。所以你看起来是无缝的。  

3. AI Infra 视角的终极真相：这就是 KV Cache 的用武之地！
星辰大海，如果你每次都把前面几万字的历史全量发给服务器，那对 GPU 来说岂不是在疯狂做重复的矩阵计算？那卡不早就烧了？

这正是你之前学的 PagedAttention 和 Prefix Caching（前缀缓存）发挥作用的地方！

前端把完整的 messages 数组（包含历史）发过去。

vLLM 收到后，发现前面的 Prompt（历史记录）我都算过一遍了，KV Cache 还在显存里！

它直接利用前缀缓存（Hash 匹配），跳过前面历史记录的计算，只算你最新发的那一句。

所以，前端发全量数据是安全的，底层引擎会帮你做“断点续传”。

⚠️ 4. 工程实战的深坑：不能无限追加！
截图里的代码有一个致命的隐患：它会无限 append 下去。
如果你聊了 100 轮，messages 数组变成了 5 万字。下一秒发过去，你的显存直接 OOM（爆显存）了。

在真实的生产系统中，你必须在代码里做“截断”或“滑动窗口”：

滑动窗口：只保留最近 10 轮的对话记录，把最早的删掉。

滚动总结：用一个轻量级模型，把前面的历史总结成 100 个字，替代掉原始历史。  

“大模型和 HTTP 协议都是无状态的，因此多轮对话本质上是‘应用层通过拼接 Prompt 维护上下文’。客户端每次请求都需要携带完整的 messages 历史记录。
在 AI Infra 层面，由于历史记录很长，如果不做优化会导致极大的 Prefill 计算开销。vLLM 通过 Prefix Caching（前缀缓存） 机制，对历史 Prompt 的 KV Cache 进行哈希匹配复用，大幅降低了 TTFT（首字延迟）。同时，为了防止上下文超长导致 OOM，工程上通常会使用滑动窗口丢弃早期历史，或者做长文本摘要来实现上下文压缩。”  


### 问  
![alt text](image-17.png)  
### 答  
 1. 为什么要搞个 Chat Template？（方言问题）
大模型因为各家训练的数据不同，它们“打招呼”的方式（也就是控制符/占位符）完全不同。

Llama 3 习惯用：<|begin_of_text|>

Qwen 习惯用：<|im_start|> 和 <|im_end|>

ChatGLM 习惯用：[Round 1]\n

如果你把 Qwen 的格式（特殊字符）喂给 Llama，Llama 会直接懵掉，输出一堆乱码（这就是为什么有时候你部署模型，发现它变傻了、开始胡言乱语，大概率是模板配错了）。

Chat Template 的职责，就是把你传进来的 messages 列表，按照模型特有的“方言”，拼接成一个大字符串。

⚙️ 2. vLLM 怎么帮你偷懒的？
截图里有一句极其关键的话：“定义在模型的 tokenizer_config.json 中。vLLM 会自动读取。”

还记得咱们前面复习的 HuggingFace 配置文件吗？tokenizer_config.json 里面就藏着一个 Jinja2（一种模板语言）格式的字符串。
当你跑 vllm serve 时，vLLM 会去读这个配置，自动按照官方规定好的格式帮你拼装。

🔍 3. 逐行拆解底下的 Jinja2 代码
截图底下的那段代码，就是一个最简单的拼接逻辑（伪代码翻译）：

jinja
{% for message in messages %}                  // C++里的：for (auto msg : messages) 遍历
  {% if message['role'] == 'user' %}           // 如果这条消息是用户发的
User: {{ message['content'] }}                 // 就拼成 "User: 你是谁？"
  {% elif message['role'] == 'assistant' %}    // 如果这条是AI回的
Assistant: {{ message['content'] }}            // 就拼成 "Assistant: 我是AI。"
  {% elif message['role'] == 'system' %}       // 如果是系统提示词
System: {{ message['content'] }}               // 就拼成 "System: 你是一个编程助手。"
  {% endif %}
{% endfor %}

{% if add_generation_prompt %}Assistant: {% endif %} // 最后加上一句 "Assistant:" 告诉模型“该你说话了”
最终发给 GPU 的并不是一个 JSON 数组，而是一整段这样的纯文本：
System: 你是一个Python助手\nUser: 怎么读文件？\nAssistant:

🚀 4. 为什么截图里说“某些情况需要手动指定”？
在真实的企业环境中，你经常会遇到以下情况：

你们公司在本地微调（SFT）了自己的模型，你们自己规定了一套奇葩的格式（比如用 ### Human: 和 ### AI:）。

开源模型自带的模板有 Bug，或者你不满意。

模型是旧的基座版（Base），没有聊天功能，没带 chat_template。

这时候，vLLM 启动就会报错：ValueError: Cannot use chat template...。
解决办法就是截图里的命令，你写一个 .jinja 文件，手动塞给 vLLM：

bash
vllm serve my-model --chat-template ./my_template.jinja  


“你在部署不同开源模型（比如 Qwen 和 Llama）时，遇到过什么格式兼容问题吗？”  
“这涉及到 Chat Template 机制。不同的 LLM 具有各自特定的对话控制符（如 Qwen 的 <|im_start|>）。在使用 vLLM 或 OpenAI 兼容接口时，必须确保应用层传入的 messages 数组，能通过对应模型的 chat_template（定义在 tokenizer_config.json 中）正确拼接成模型训练时的格式。如果模板不匹配，会导致模型无法理解指令，甚至生成乱码。
在实际部署中，我通常依赖 vLLM 自动读取模板；如果是微调的自定义模型，我会通过 --chat-template 参数注入自定义的 Jinja2 模板。另外，在做 Prefix Caching（前缀缓存） 时，模板的一致性也极其关键，如果每次拼接都不一样，前缀缓存将完全失效。”  


### 问  
Llama: <|begin_of_text|>, Qwen: <|im_start|>, ChatGLM: Round 1
没有直观感知  
### 答  
直观场景还原：给大模型看“剧本”
假设你现在的 messages 数组是这样的：

json
[
  {"role": "system", "content": "你是一个Python助手"},
  {"role": "user", "content": "怎么读文件？"}
]
如果不用 Chat Template，直接把这坨 JSON 塞给大模型，模型会直接懵掉，因为它没受过这种语法训练。

Chat Template 的作用，就是把它渲染成该模型训练时见过的“剧本格式”：

🟢 如果是 Qwen 模型（用 <|im_start|> 切割）
它会拼装成这样发给 GPU：

text
<|im_start|>system
你是一个Python助手<|im_end|>
<|im_start|>user
怎么读文件？<|im_end|>
<|im_start|>assistant
直观感知：<|im_start|> 和 <|im_end|> 就像是剧本里的“人物台词框”。告诉 Qwen：“注意，下面这段话是 system 说的，说完到这里结束。接着是 user 说的……”

🔵 如果是 Llama 3 模型（用 <|begin_of_text|> 和 <|start_header_id|> 切割）
它会拼装成这样：

text
<|begin_of_text|><|start_header_id|>system<|end_header_id|>

你是一个Python助手<|eot_id|><|start_header_id|>user<|end_header_id|>

怎么读文件？<|eot_id|><|start_header_id|>assistant<|end_header_id|>
直观感知：Llama 的符号极其繁琐，<|begin_of_text|> 就像剧本开头的“第一幕，开始”。

🟡 如果是 ChatGLM 模型（用 [Round 1] 切割）
它拼装出来是这样的纯文本：

text
[Round 1]

问：你是一个Python助手
答：
问：怎么读文件？
答：
直观感知：ChatGLM 最简单粗暴，它训练的时候就是这种像做笔记一样的问答格式。你如果不加 [Round 1]，它根本不知道在和你对话。

💻 C++ 视角的类比：这不就是 JSON 序列化吗？
作为 C++ 程序员，你可以把 Chat Template 理解为自定义的序列化协议。

你要在网络上传输一个 C++ 的 struct User，你要么把它转成 JSON，要么转成 Protobuf。
大模型没有通用的 JSON 协议，Qwen 有 Qwen 的协议，Llama 有 Llama 的协议。
Chat Template（那个 Jinja2 模板）就是各自的 .proto 文件。  


### 问  
Qwen模型，用<|im_start|>切割输入了，那还需要Jinja2吗  
### 答  
如果只是为了跑通一个最简单的单轮对话，你完全可以手动拼接，不需要 Jinja2。但在真实的 AI 生产环境（vLLM 源码、HuggingFace 标准）里，必须用 Jinja2。  

1. 手动拼接的“地狱”：你需要写多少个 if-else？
假设你写了一段 C++ 代码（或者 Python 代码），试图手动把 messages 数组拼成 Qwen 能懂的格式。

cpp
// 伪代码：你手动拼接字符串
string prompt = "";
for (auto& msg : messages) {
    if (msg.role == "system") {
        prompt += "<|im_start|>system\n" + msg.content + "<|im_end|>\n";
    } else if (msg.role == "user") {
        prompt += "<|im_start|>user\n" + msg.content + "<|im_end|>\n";
    } else if (msg.role == "assistant") {
        prompt += "<|im_start|>assistant\n" + msg.content + "<|im_end|>\n";
    }
}
// 最后还要加上让模型开始说话的标识
prompt += "<|im_start|>assistant\n";
这看起来还能接受，对吧？
但是，真正的业务场景极其复杂：

如果没有 System Prompt 怎么办？（比如用户直接用 API 发了一句 User 消息）。

如果有工具调用（Function Calling）怎么办？ Qwen 的工具调用格式极度复杂，不仅要拼 <tool_call>，还要把 JSON schema 塞进去。

如果是多模态（图文混排）怎么办？ 图片的标记怎么插入？

最致命的：如果老板明天让你把底层模型从 Qwen 换成 Llama 3 怎么办？ Llama 3 的格式是 <|begin_of_text|>...。你上面这段代码全部作废，得重写一遍。

这就是硬编码（Hardcoding）带来的维护灾难。

🪄 2. Jinja2 是如何拯救世界的？
Jinja2 本质上是一个配置化、可编程的字符串解析引擎。

HuggingFace 规定，模型作者在发布模型时，必须用 Jinja2 语法把拼接逻辑写在 tokenizer_config.json 里。
这就相当于：模型作者把 if-else 的脏活累活全干完了，打包扔给了你。

vLLM 拿到这个模板后，底层直接执行一行代码：

python
final_prompt = jinja2_template.render(messages=messages)
无论你的 messages 有多复杂，无论模型要换什么格式，vLLM 的 C++/Python 源码一行都不用改。 因为所有的格式控制，都通过 Jinja2 配置文件（模板）动态渲染出来了。这就是面向配置/数据驱动编程的威力。

💻 3. 一个真实 Qwen 的 Jinja2 模板长什么样？
在 Qwen 的官方仓库里，它真实的模板大概是这样的（截取核心部分）：

jinja
{% for message in messages %}
    {% if loop.first and message.role != 'system' %}
        {{ '<|im_start|>system\nYou are a helpful assistant.<|im_end|>\n' }}
    {% endif %}
    {{ '<|im_start|>' + message.role + '\n' + message.content + '<|im_end|>\n' }}
{% endfor %}
{% if add_generation_prompt %}
    {{ '<|im_start|>assistant\n' }}
{% endif %}
你看，连“如果没有 system 提示词，自动帮你注入一个默认的 helpful assistant”这种容错逻辑，Jinja2 模板里都替你写好了！

如果换成了 Llama，只要把这个模板替换掉，底层的推理计算毫无影响。

🎯 
如果问：“既然大模型是用特殊字符（如 <|im_start|>）切分的，为什么还需要引入 Jinja2 模板引擎，直接在代码里用字符串拼接不行吗？”

“在简单的单轮场景下，硬编码字符串拼接确实可行。但在工业级推理引擎（如 vLLM）和复杂多模态/Agent 场景下，必须使用 Jinja2。
因为不同模型（Qwen、Llama）的控制符和对话结构差异极大，且存在工具调用、缺省系统提示词、多轮图文等复杂逻辑。如果采用硬编码，会导致代码与特定模型强耦合，维护成本极高。
Jinja2 提供了一种‘面向配置驱动’的解决方案。模型作者在 tokenizer_config.json 中内置 Jinja2 模板，推理引擎通过 render 接口动态生成最终 Prompt。这种设计实现了架构解耦，让推理引擎能够零成本适配成百上千种不同的开源模型。”  


### 问  
千问带chat template了吗  
### 答  
是的，通义千问（Qwen）系列模型是自带 Chat Template 的。

这不仅意味着你不需要手动去拼 <|im_start|> 这些特殊字符，而且它的模板里还内置了对工具调用（Function Calling）等复杂场景的支持，体现了很高的工程成熟度。  

它会以什么形式存在？
Qwen 的 Chat Template 遵循 HuggingFace 标准，就存放在模型目录下的 tokenizer_config.json 文件里。这个字段的值就是一段 Jinja2 模板代码，vLLM 或 Transformers 库在启动时会自动读取它。

💡 为什么 Qwen 的模板很强大？
除了基础的对话拼接，Qwen 的 Chat Template 还内置了对以下高级特性的支持：

工具调用（Tools/Function Calling）：模板里直接包含了如何将外部工具的定义（Schema）注入到 System Prompt 中的逻辑，这让 Qwen 能原生支持 Agent 和 Function Calling 场景。

思考模式开关：对于 Qwen3 等模型，你可以在调用时通过模板参数（如 enable_thinking=False）来控制模型是否输出内部的“思考过程”。  



###  理解chat template jinja2  千文<|im_start|>  
用jinja2还是为了把输入切成<|im_start|>吗  
### 答  
你的直觉捕捉到了一个关键点，但这里有一个概念的错位：Jinja2 不是用来“切”输入的，它是用来“拼”输入的。

你之所以产生这个疑问，是因为你把 “拼装特殊字符（Jinja2）” 和 “切分成 Token（Tokenizer）” 搞混了。

我们用底层流水线的视角，把从你发微信到 GPU 计算的过程拆成三步，你就彻底明白了：  

流水线的三个独立工序
第一步：Jinja2（排版工）—— 负责“拼”

输入：你写的 JSON 数组 [{"role": "user", "content": "你好"}]

动作：Jinja2 引擎读取 Qwen 的模板，按照规则，把上面的 JSON 变成一段纯文本字符串。

输出：<|im_start|>user\n你好<|im_end|>\n<|im_start|>assistant\n (这全是人类可读的字符)。

第二步：Tokenizer（切片工）—— 负责“切”

输入：第一步生成的那段纯文本字符串。

动作：分词器（底层是 BPE 算法，用 C++ 或 Rust 写的）查词表，把这段文本切成一个个数字 ID。

输出：[151644, 872, 198, 108386, 151645, 198, 151644, 77091, 198] (这就变成了模型认识的数字)。

注意：Qwen 的 Tokenizer 早就把 <|im_start|> 这个整体，映射成了词表里的一个特殊 ID（比如 151644）。

第三步：大模型（计算工）—— 负责“算”

输入：第二步生成的数字数组。

动作：把数字变成向量，在 GPU 里狂做矩阵乘法。

🎯 那么，用 Jinja2 到底是为了什么？
如果仅仅是为了拼几个 <|im_start|>，用 Python 的字符串拼接（+ 号）确实也能干。但用 Jinja2 是为了解决极其复杂的业务逻辑：

角色转换：如果用户没写 System Prompt，Jinja2 会自动在开头偷偷加一个默认的 System Prompt（这是硬编码很难处理的）。

多轮对话：Jinja2 的 {% for %} 循环可以把 10 轮对话完美地拼接在一起。

工具调用（Agent）：如果你传了外部工具的 JSON Schema，Jinja2 会负责把工具列表极其精确地塞进特定的 <tools> 标签里。

特殊规则：比如 Qwen 的思考模式，Jinja2 会判断要不要加上 <|think|> 这种标记。

结论：Jinja2 是生成文本的规则引擎，Tokenizer 是转换数字的翻译官。Jinja2 拼出带有 <|im_start|> 的文本，是为了让后面的 Tokenizer 能够准确地把它们切成模型认识的数字。

“Jinja2 与 Tokenizer 处于完全不同的处理阶段。Jinja2 负责应用层的逻辑拼接，它将结构化的 messages 渲染成带有特殊控制符（如 Qwen 的 <|im_start|>）的纯文本。而 Tokenizer 负责底层的数字化，利用词表将这段纯文本切分并映射为 Token IDs 供模型计算。工业界使用 Jinja2 而非硬编码，是因为模板能够统一处理不同模型的方言，以及多轮对话、工具调用等复杂的动态逻辑。”  


### 问  
Jinja2 和 chat template什么关系  

### 答  
用一句话理清它们的关系：Chat Template 是“业务规范”，Jinja2 是“实现这个规范的编程语言”。

具体来说：Chat Template 是一段用 Jinja2 语法写成的字符串代码。

我们用 C++ 老兵的视角，把这两者的层级关系彻底拆解：

🧩 1. 它们到底是什么？
Jinja2（工具/引擎）：它是一个纯纯的第三方 Python 库，提供了解析 {% if %}、{% for %} 等语法的能力，并且能把变量替换进去。它跟 AI 没半毛钱关系，做 Web 开发的人经常用它来生成 HTML 页面。

Chat Template（业务规范/数据）：它是 HuggingFace 规定的一个标准字段。模型作者需要把“怎么拼接对话”的规则，写到这个字段里。

📦 2. 它们在实际代码中长什么样？
当你从 HuggingFace 下载 Qwen 模型时，打开它的 tokenizer_config.json 文件，你会看到这样一个结构：

json
{
  "tokenizer_class": "Qwen2Tokenizer",
  "chat_template": "{% for message in messages %}{% if message['role'] == 'user' %}...{% endif %}{% endfor %}"
}
你看 "chat_template" 后面的那段长长的、带 {% %} 的字符串，它就是 Chat Template。

它刚好是用 Jinja2 的语法写出来的。

⚙️ 3. 它们是怎么配合工作的？
vLLM 在启动的时候，底层执行的代码逻辑大概是这样的：

python
1. vLLM 读取配置，拿到了 Chat Template 字符串（业务数据）
chat_template_str = tokenizer_config["chat_template"]

2. vLLM 把这个字符串丢给 Jinja2 引擎（工具）
template_engine = jinja2.Template(chat_template_str)

3. Jinja2 引擎开始干活，把 messages 变量填进去并执行逻辑
final_prompt = template_engine.render(messages=user_messages)
💡 4. 为什么要用 Jinja2 这种语法来写？
因为拼接对话这件事，逻辑极其复杂。如果不用 Jinja2，模型作者就得用 Python 手写一个庞大的 if-else 函数去处理各种边界情况。

用了 Jinja2，模型作者就可以在 JSON 里以极简的代码实现复杂的控制流：

循环：{% for message in messages %} （处理多轮对话）

条件判断：{% if message['role'] == 'user' %} （判断是谁说的话）

默认值：{% if loop.first and message['role'] != 'system' %} （如果用户没填系统提示词，自动补一个默认的）

：“聊聊大模型是如何处理 Chat Template 的？”

“Chat Template 和 Jinja2 是业务规范与底层引擎的关系。HuggingFace 规定，模型必须在其 tokenizer_config.json 中提供 chat_template 字段。这个字段的内容，是模型作者使用 Jinja2 模板语法编写的一段代码。
当推理引擎（如 vLLM）加载模型时，会提取这段 Jinja2 字符串，并结合用户传入的 messages 数组，调用 Jinja2 引擎进行渲染，从而生成带有特殊控制符的纯文本 Prompt。这种将‘拼接逻辑（Jinja2 模板）’与‘引擎代码（vLLM 框架）’解耦的设计，使得 vLLM 能够零代码修改，原生适配所有开源大模型的差异化格式。”  


vLLM 作为一个通用推理引擎，它不想、也不该去维护 Qwen 怎么分词、Llama 怎么分词。
所以它的做法是：

加载模型时，去读 HuggingFace 格式的 tokenizer_config.json。

找到里面的 chat_template 字段，把这个极长的字符串提取出来（这就是你看到的那些 {% for %} 代码）。

把这个字符串丢给底层的 Jinja2 引擎：Template(提取出来的字符串).render(messages=messages)。

这就像什么？
vLLM 是一个“万能烹饪机（Jinja2引擎）”。至于今天做川菜还是粤菜，它不管，它让你把“菜谱（chat_template字符串）”带过来，它照着菜谱执行。  

“vLLM 内部确实将其作为基础依赖集成了 Jinja2 库，但它采用了一种‘引擎驱动 + 模板动态提取’的架构。vLLM 不会在代码中硬编码任何模型的拼接逻辑。它会在初始化时，动态读取 HuggingFace 模型配置中的 chat_template 字符串，将其注入 Jinja2 引擎进行渲染。这种设计彻底解耦了‘推理框架代码’与‘模型提示词规范’，使 vLLM 具备了极其强大的泛化能力，能够零成本适配业界所有主流模型。”  




## 并行策略与多 GPU 部署  
单卡放不下的模型，或者需要更高吞吐量时，就需要多卡部署。vLLM 支持四种并行策略，可以灵活组合。  
### 1. Tensor Parallelism（张量并行）  
原理  
把模型参数按层切分到多张 GPU 上。比如 70B 模型有 80 层 Transformer，2 卡 TP 时每张卡负责 40 层的前向传播。
更准确地说，TP 是在每个注意力头和 MLP 层内部切分：每张卡计算一部分注意力头和一部分 MLP
中间维度，然后通过 AllReduce 聚合结果。  
适用场景  
 单卡放不下的模型（如 70B 需要两张 A100）
 想加速单次推理（更多 GPU 并行计算）  
配置  
vllm serve Qwen/Qwen2.5-72B-Instruct --tensor-parallel-size 2
llm = LLM(model="Qwen/Qwen2.5-72B-Instruct", tensor_parallel_size=2)  

性能特点  
 通信开销：每层都需要 AllReduce，GPU 之间需要高速互联（NVLink 最佳，PCIe 也可以但带宽是瓶颈）
 线性加速比：理想情况下 2 卡速度接近 2 倍，但通信开销会吃掉一部分
 显存分配：每张卡只存一半参数 + 对应的 KV Cache  
源码中的并行配置  
从 vllm/config/parallel.py 中可以看到 TP 相关配置：  
DistributedExecutorBackend = Literal["ray", "mp", "uni", "external_launcher"]
默认使用 mp（多进程）作为分布式后端。多节点时用 ray。  



## 一点思考，抬头看看路  

见 谷歌  ai聊天  


###  socket bind listen accept connect  回顾  




先看调用顺序
服务端（vLLM / 你的 C++ 网关）：

text
socket() → bind() → listen() → accept() → read/write → close()
客户端（curl / 浏览器）：

text
socket() → connect() → write/read → close()
🔧 五个函数逐个拆
1. socket() —— 造一个“通信端点”
cpp
int socket(int domain, int type, int protocol);
作用：在内核里创建一个 socket 对象，返回文件描述符 fd。

关键参数：

domain：AF_INET（IPv4）、AF_INET6

type：SOCK_STREAM（TCP）、SOCK_DGRAM（UDP）

protocol：一般填 0，自动匹配。

返回值：成功返回 fd（非负整数），失败返回 -1 并设置 errno。

底层：此时只是分配了一个内核结构，还没绑定任何地址，也没开始监听。

2. bind() —— 把 socket 和 IP:端口 绑定
cpp
int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
作用：给 socket 指定本地 IP 和端口。

关键点：

服务端必须 bind，否则内核随机分配端口，客户端不知道连哪。

客户端通常不需要手动 bind，connect 时内核自动分配源端口。

底层：把 sockaddr_in 里的 sin_addr、sin_port 写入内核 socket 结构。

常见坑：端口被占用报 EADDRINUSE，解决方法是 setsockopt 开启 SO_REUSEADDR。

字节序：端口用 htons()，IP 用 inet_pton() 转换。

3. listen() —— 转为“被动监听”，创建队列
cpp
int listen(int sockfd, int backlog);
作用：把 socket 从“主动”变成“被动监听”状态，等待客户端来连。

关键参数 backlog：全连接队列（已完成三次握手、等待 accept 取走）的最大长度。生产环境别用 5，用 1024/4096 或 SOMAXCONN。

底层：内核开始维护两个队列：

SYN 队列（半连接）：收到 SYN，回了 SYN+ACK，等最后 ACK。

Accept 队列（全连接）：三次握手完成，状态 ESTABLISHED，等应用层 accept()。

返回值：成功 0，失败 -1。

4. accept() —— 从队列里取一个已完成连接
cpp
int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
作用：从全连接队列里取出一个已经完成三次握手的连接，返回一个新的 fd。

核心区别：

sockfd 是监听 fd（迎宾员），永远留着继续接客。

返回的新 fd 才是和这个具体客户端通信的通道。

参数 addr：可选，填 NULL 表示不关心对端地址；否则内核填入客户端 IP 和端口。

阻塞行为：默认阻塞，队列空就睡；如果监听 fd 设为非阻塞，队列空时返回 -1 且 errno == EAGAIN/EWOULDBLOCK。

高并发坑：用 epoll 时，accept 要放进 while 循环，一直取到返回 EAGAIN 为止，否则会漏连接。

5. connect() —— 客户端发起三次握手
cpp
int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
作用：客户端主动向服务端发起连接，底层触发 TCP 三次握手。

阻塞行为：默认阻塞，直到三次握手完成（或失败）才返回。

非阻塞行为：返回 -1，errno == EINPROGRESS，表示握手进行中，后续用 epoll 监听可写事件判断成功与否。

返回值：成功 0，失败 -1（ECONNREFUSED 表示端口没监听/被拒，ETIMEDOUT 表示超时）。

💻 最小服务端骨架（帮你唤醒肌肉记忆）
cpp
int listen_fd = socket(AF_INET, SOCK_STREAM, 0);

int opt = 1;
setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

sockaddr_in addr{};
addr.sin_family = AF_INET;
addr.sin_addr.s_addr = htonl(INADDR_ANY); // 0.0.0.0
addr.sin_port = htons(8000);
bind(listen_fd, (sockaddr*)&addr, sizeof(addr));

listen(listen_fd, 4096);

while (true) {
    sockaddr_in client_addr{};
    socklen_t len = sizeof(client_addr);
    int conn_fd = accept(listen_fd, (sockaddr*)&client_addr, &len);
    // conn_fd 才是和这个客户端通信的 fd
    // read(conn_fd, ...) / write(conn_fd, ...)
    close(conn_fd);
}
🚀 结合 AI Infra 的实战要点
vLLM/网关启动时：底层 Uvicorn/FastAPI 就是按这套流程 socket → bind → listen，监听 8000 端口。

高并发必做：SO_REUSEADDR 防止重启时端口占用；backlog 调大防止突发流量被拒；监听 fd 设非阻塞 + epoll + accept 循环到 EAGAIN。

排查连接失败：ECONNREFUSED 查端口是否 listen；连接超时查防火墙/路由/backlog 是否溢出（ss -lnt 看 Recv-Q/Send-Q）。

accept 返回新 fd 这一点和你在 vLLM 里看到的“监听端口一直活着，单个客户端断开不影响其他连接”完全对应。

一句话记忆：socket 造端点，bind 定门牌，listen 开迎宾队列，accept 领进专属服务员，connect 是客户端敲门发起握手。  


- 关于accept  

正常服务端的流程是：

text
socket() → bind() → listen(fd, backlog) → while(true) { conn = accept(fd); ... }
但书里的代码是：

cpp
socket();
bind();
listen(sock, backlog); // 只监听，不取连接
while (!stop) {
    sleep(1);          // 主线程啥也不干，纯挂着
}
这样做会发生什么？

客户端（多次执行 telnet）发来 SYN，发起三次握手。

内核完成握手后，把连接放进全连接队列（Accept 队列）。

因为程序不调用 accept()，这些连接就没人取走，全堵在队列里。

队列长度上限就是 backlog（实验里故意设为 5）。

当连接堆满后，后续/正在握手的连接就会出现排队、被丢弃，客户端会卡住或收到 ECONNREFUSED。

作者在旁边不断执行 netstat -nt | grep 12345，正好抓到了 5 条 SYN_RECV 状态的记录（代码清单 5-4），直观证明了监听队列的存在和上限。

🔍 代码清单 5-4 为什么是 SYN_RECV？
SYN_RECV（SYN_RCVD）表示：服务端收到了 SYN，回了 SYN+ACK，但还在等客户端最后的 ACK。

为什么卡在这？

一方面队列被打满（backlog=5），内核不再接收新的完成连接，导致握手无法正常完成；

另一方面程序压根没 accept()，全连接队列无法被消费腾空。

所以你会看到一堆连接停在 SYN_RECV，这正好被用来演示“队列满了会怎样”。

🆚 真实的服务端（如 vLLM / 你的 C++ 网关）必须写 accept()
在真正的高并发服务里：

listen_fd 只负责监听，永远不会直接收发数据。

必须循环调用 accept()，把已完成握手的连接从队列里取出来，返回新的 conn_fd。

只有取走了，队列空位才会释放，新客户端才能继续顺利连进来。

配合 epoll 时，监听 fd 可读就说明有新连接到队列，要在一个 while 循环里一直 accept() 到返回 EAGAIN 为止，防止漏连接。

一句话总结：
书里这段代码是为了做实验故意“只 listen 不 accept”，把内核的监听队列当成一个蓄水池灌满，用来观察 backlog 和 SYN_RECV 状态；真实服务端必须在循环里不断 accept() 把水舀走，否则服务就堵死了。



### listen的意义  
设置这个listen队列的意义是什么，设置100和设置50有区别吗，accept处理一个就把队列腾出来了，设置100和50没有本质区别？  

1. listen 队列的本质：解耦“三次握手”和“应用层 accept”
TCP 三次握手是内核完成的，不需要你的程序参与。但握手完成后，这个连接必须由你的程序调用 accept() 取走，才能开始 read/write。

如果中间没有队列：

每完成一个握手，就必须立刻 accept()，否则连接就丢。

但应用层可能正忙着处理别的业务（比如 GPU 推理、解析请求、写日志），不可能时时刻刻秒级 accept。

listen 队列就是内核和应用层之间的缓冲池（生产者-消费者模型）：

生产者：内核完成三次握手的连接（不断 push 进队列）。

消费者：你的 accept()（从队列 pop 出来）。

backlog：这个缓冲池的容量。

⚖️ 2. 50 和 100 有没有本质区别？
功能上没有本质区别，都是同一个队列；但容量上有区别，决定了“抗突发能力”。

对比	backlog=50	backlog=100
最大排队待 accept 连接数	约 50	约 100
日常平稳流量	够用，和 100 没区别	够用
瞬时突发 80 个连接	可能溢出，后续被丢/拒/重传	能吸收，正常完成
突发 150 个连接	溢出严重	也溢出，但能多扛一波
所以：

平稳流量下，确实“没本质区别”：accept 很快，队列一直很浅。

突发流量下，有区别：50 更容易溢出，100 能多吸收一倍的瞬间洪峰。

🚨 3. 为什么 accept 处理一个腾一个，还是可能满？
因为 accept 的速度不是恒定的，它取决于：

主线程是否被阻塞：如果主线程在跑 GPU 同步任务、处理慢业务，accept() 会延迟。

单个连接处理耗时：accept 取出来后，还要分配内存、初始化会话、鉴权等，不是零成本。

事件循环调度：epoll 里监听 fd 可读才去 accept，如果其他事件（比如模型推理）占满了循环，accept 就被推迟。

突发 SYN 洪峰：比如 1000 个客户端同时启动，内核瞬间完成大量握手，accept 根本来不及取。

队列就是用来吸收这种“生产者瞬间爆发、消费者暂时跟不上”的时间差。

📉 4. 溢出了会怎样？
Linux 2.2 之后，backlog 主要限制全连接队列（accept 队列）。队列满时：

默认 tcp_abort_on_overflow=0：内核丢弃最后的 ACK 或不再接收新连接，客户端会重传 SYN/ACK，表现为连接慢、超时。

若设为 1：直接回 RST，客户端收到 ECONNREFUSED。

另外，半连接队列（SYN_RCVD）由 /proc/sys/net/ipv4/tcp_max_syn_backlog 控制，和 backlog 是两套东西，但共同决定抗 SYN 洪峰能力。

🔧 5. 结合 AI Infra / vLLM 场景
vLLM 启动 HTTP 服务时，Uvicorn 底层会 listen(fd, backlog)。如果 backlog 太小，模型服务刚启动、大量客户端同时连入时，容易丢连接。

你的 C++ 高并发网关也一样：监听 fd 可读时，必须在一个 while 循环里不停 accept() 直到返回 EAGAIN，把队列尽量抽干；否则队列堆积，新用户连不进来。

如果业务线程处理慢，可以把 accept 到的 fd 快速扔进线程池/事件循环，避免 accept 线程本身被阻塞。

“listen 队列是内核完成三次握手与应用层 accept 之间的生产者-消费者缓冲池。backlog 决定全连接队列容量。它和 50、100 的功能相同，但容量不同：平稳流量下 accept 消费快，队列很浅，50 和 100 没区别；突发流量下，accept 来不及消费，容量大的能吸收更多瞬间握手，容量小的更容易溢出，导致客户端重传、超时或收到 RST。生产环境通常设置为 1024/4096，并配合 somaxconn、tcp_max_syn_backlog 和快速 accept 循环，防止突发流量和 SYN 洪峰打满队列。”

一句话：accept 处理一个腾一个没错，但队列的意义是在“来不及腾”的那一瞬间兜底；50 和 100 的差别，就是兜底能力的差别。




##  大模型推理回顾  
QKV  
每个词生成QKV 然后每个词的Q需要与所有词的K和V进行运算  
增量计算 仅需计算新词的Q向量， 与KV 缓存中其他词的K和V做运算。  



## vllm回顾  
vLLM 经历了一次重大的架构升级：
 V0（2023-2024）：初代架构，PagedAttention + Continuous Batching，奠定了核心优势  
 V1（2024-至今）：多进程架构重构，API Server / Engine Core / GPU Worker 分离，调度更高效，Chunked
Prefill 默认开启  


### PagedAttention：像操作系统管理内存一样管理 KV Cache  
- 消除碎片：不再有"包间空座"问题  
- 显存利用率高：同样显存能服务更多并发请求
- 支持内存共享：同一 system prompt 的多个请求可以共享 KV Cache block  

即：  
- 不需要连续的物理内存——逻辑上连续，物理上可以散落各处
- 按需分配——用了才占物理页，不用就归还
- 可以共享——多个进程映射到同一个物理页  

即 kv cache的分块管理  
每个 block 固定存放 16 个 token 的 KV 数据（源码 CacheConfig.DEFAULT_BLOCK_SIZE = 16）。请求需要新 block
时，从空闲池里拿一个；不需要了，归还空闲池。

### Continuous Batching：不等齐，来了就干  
- 注意这个设计哲学：没有"decoding phase"和"prefill phase"的区分。每个请求只有"已计算多少token"和"需要计算多少 token"两个状态。调度器的工作就是让前者追上后者——极其简洁的抽象。  
- V1 架构最惊艳的设计，在于它抛弃了传统框架对 Prefill 和 Decode 阶段的状态机区分。它将所有请求抽象为‘已计算 Token’和‘总需计算 Token’两个数值。调度器维护一个全局的 token_budget（计算预算），在每个循环中优先补齐运行中请求的差值，再分配新请求，并在显存不足时执行抢占。

### OpenAI 兼容 API：零代码迁移  

### 丰富的并行策略  
- TP
模型参数按层切分到多 GPU

- PP
模型层分阶段分布到不同 GPU  

- DP
复制模型，并行处理不同请求批次  

- EP
MoE 模型的专家网络分布到多 GPU  


### Chunked Prefill（分块预填充）  
- 问题：长上下文的 prefill 是个大活
- 解决：把 prefill 分块  
关键设计：优先保证 decode 请求的延迟。每个迭代中：
 先给所有 decode 请求分配 1 个 token 的 budget。
 剩余的 budget 才用来做 prefill 的 chunk
这样 decode 请求（用户正在等输出的）不会被长 prefill 阻塞。  


### 大模型在线服务  
 离线推理适合批量处理，但如果你要让其他应用调用模型，就需要把模型跑成服务。vLLM 内置了 OpenAI 兼容的 API服务器，零配置迁移。
- Chat Template 机制
Chat Template 是用 Jinja2 写的模板，定义在模型的 tokenizer_config.json 中。vLLM 会自动读取。  
不同模型对应自己不同的Chat Template，vllm自动识别，然后拼接成一个大字符串。  


## 启动服务  
- vllm serve Qwen/Qwen2.5-7B-Instruct  

- vllm serve Qwen/Qwen2.5-7B-Instruct \
  --host 0.0.0.0 \              # 监听地址
  --port 8000 \                  # 监听端口
  --api-key your-secret-key \    # API Key（可选，用于鉴权）
  --served-model-name my-model   # 在 API 中显示的模型名（默认用原始模型名）  
- vLLM 的 CLI 定义在 vllm/entrypoints/cli/main.py 中，支持以下子命令：
子命令    说明
vllm serve启动 OpenAI 兼容 API 服务器
vllm chat交互式聊天
vllm complete交互式文本补全
vllm bench基准测试
vllm collect-env环境诊断
vllm run-batch批量运行  


1. 六个子命令分别怎么用、什么时候用  


| 子命令 | 干什么| 典型敲法 / 场景|
| --- | --- | --- |
|vllm serve| 启动 OpenAI 兼容的 HTTP API 服务器（常驻进程）| 生产部署、给前端/网关/curl 调用。你已经跑通的就是这个。|
|vllm chat |在终端里直接启动交互式聊天 | 本地快速试模型对话效果，不用另开 curl。|
|vllm complete	|终端交互式文本补全（接龙）	|验证 Base 模型或 /v1/completions 效果。|
|vllm bench	|做基准测试/压测	|测吞吐量 TPS、首字延迟 TTFT、并发瓶颈；面试聊性能调优时很有用。|
|vllm collect-env	|收集环境诊断信息	|排查 CUDA、PyTorch、驱动、依赖版本问题，或提交 issue 时用。|
|vllm run-batch	|离线批量跑一堆请求	|不需要 HTTP 服务，直接读一批 JSON/JSONL 输入跑完输出，适合离线任务。|  


3. 几个子命令的具体示例
① vllm chat（终端直接聊）

bash
vllm chat --model Qwen/Qwen2.5-7B-Instruct
进去后直接输入问题就行；也支持连接已经启动的服务（取决于版本，可用 --help 看是否支持 --url）。

② vllm complete（文本接龙）

bash
vllm complete --model facebook/opt-125m  
③ vllm bench（压测）
不同版本命令略有差异，常见用法类似：

bash
vllm bench throughput --model Qwen/Qwen2.5-7B-Instruct
 或
vllm bench latency --model Qwen/Qwen2.5-7B-Instruct
就是自动构造一批请求，统计 TPS、TTFT、总延迟。你之前手算并发度 N 和延迟曲线，这个命令就是拿来实测的。  

Throughput 测试：重点看 总 tokens/s、GPU KV cache 利用率、并发数。

Latency 测试：重点看 TTFT（首字延迟）、TPOT（每 token 时间）、端到端延迟。

④ vllm collect-env（环境体检）

bash
vllm collect-env
打印一堆驱动、CUDA、PyTorch、GPU、依赖信息，排查“为什么跑不起来”很实用。

⑤ vllm run-batch（离线批处理）
通常读取一个 JSONL 文件，一行一个请求，批量生成结果，适合不想起 HTTP 服务的批处理场景。  


###  同一次对话，为什么会出现两个角色的情况
![alt text](image-18.png)  

其实在 Chat Completions API 里，一次请求不是“一句话”，而是一整段“剧本”。模型需要靠 role 来分清：哪句是规矩，哪句是用户的问题，哪句是模型之前说过的回答。  

三个角色分别是谁
|role	|含义	|在这个例子里|
|---|---|---|
|system	|系统指令 / 人设 / 规则	|“你是一个技术助手”|
|user	|用户实际输入的问题	|“解释一下 Transformer 的自注意力机制”|
|assistant	|模型（AI）的回复	|本次请求暂时没有；多轮对话时会把上一轮回答追加进来|  

为什么不能直接拼成一句话？
如果去掉 role，直接把文本拼成：
你是一个技术助手 解释一下 Transformer 的自注意力机制

模型会分不清：

前半句是指令，还是用户粘贴的普通文本？

哪部分是它应该遵守的设定？

哪部分是用户要它回答的问题？

加上 role 后，底层的 Chat Template（Jinja2） 会把它渲染成模型训练时见过的格式，类似：
<|im_start|>system
你是一个技术助手<|im_end|>
<|im_start|>user
解释一下 Transformer 的自注意力机制<|im_end|>
<|im_start|>assistant  



多轮对话时角色会更多
第二轮时，messages 会变成：  
[
  {"role": "system", "content": "你是一个技术助手"},
  {"role": "user", "content": "解释一下 Transformer 的自注意力机制"},
  {"role": "assistant", "content": "自注意力机制是……"},
  {"role": "user", "content": "那 KV Cache 呢？"}
]  
这里 system、user、assistant 全都出现，是因为要把完整剧本带给模型，它才知道上下文。  


结合 AI Infra 的意义
- 无状态：HTTP 和模型本身不记历史，所以每次都要把带角色的 messages 全量发过去，靠角色还原上下文。

- Chat Template 依赖 role：Jinja2 模板就是按 role 分支拼接的，角色错了，模板渲染就错，模型就会胡言乱语。

- Prefix Caching：很多请求的 system 角色内容相同，vLLM 会把这段前缀的 KV Cache 缓存起来，多个用户共享，省显存、降 TTFT。

- 权限与安全：system 一般由应用/平台控制，user 是外部输入；角色区分也方便网关做审计和过滤。

一句话：同一次请求里出现多个角色，是因为你发给模型的不是“一句话”，而是一段带说话人标签的对话剧本。





### 服务端参数调优  
这些参数直接影响服务的吞吐量和延迟，是生产部署的核心配置。  
![alt text](image-19.png)

- 参数解释  

|参数	|默认值	|作用	|怎么调（实战建议）|  
| --- | --- | --- |---|  
|--max-model-len	|模型最大长度	|单条请求最大上下文长度（含输入+输出）|	不跑长文本就设小，如 4096 或 8192。设太大浪费 KV Cache，甚至启动 OOM|
|--max-num-seqs	|128	|同一时刻最多并发处理多少条序列（并发度 N 的上限）	|显存紧就调小，比如 16/32/64；并发压测可调大，但受 KV Cache 容量限制|
|--max-num-batched-tokens	|自动	|每次调度迭代最多喂给 GPU 的 token 数（Chunked Prefill 的预算）	|大值 → TTFT 更好（长 Prefill 快点算完）；小值 → ITL（逐字间隔）更平滑。常用 2048/4096|
|--gpu-memory-utilization	|0.9	|vLLM 最多占多少比例的 GPU 显存	|建议 0.85~0.9。太高容易 OOM/挤爆系统，太低 KV Cache 池变小并发上不去|
|--enable-prefix-caching	|False	|开启前缀缓存，相同前缀（如 system prompt）共享 KV Cache|	大量请求共用 system 提示词时强烈建议开，省显存降 TTFT|
|--enforce-eager	|False	|禁用 CUDA Graph，用 eager 模式执行	|调试/排错时开（报错时更容易定位）；生产别开，会变慢|  



- max-num-seqs	解释  
vLLM 内部调度器维护一个 RUNNING 队列。max-num-seqs 限制的就是 running.size() 的上限。超过这个数的请求，只能留在 WAITING 队列里等，不能进这一轮的 GPU Batch。  

- max-num-batched-tokens 解释  
调大调小的影响

|设置	|效果|
|---|---|
|值大（如 4096/8192）|	一轮能吞更多 token，长 prefill 更快算完 → TTFT 更好；但一轮 GPU 计算时间长，decode 的逐字间隔可能变差|
|值小（如 512/1024）	|每轮很快算完，decode 吐字更平滑 → ITL 更好；但长 prefill 要被切更多轮，TTFT 变差|  

一句话总结  
max_num_batched_tokens 就是调度器每一轮循环里，允许打包送给 GPU 做一次 forward 的 token 总预算。
decode 请求每个先扣 1 个预算，剩下的预算给 prefill 按块分配；预算不够，长 prompt 就被 Chunked Prefill 切成多轮算。它不是单个请求的长度限制，而是整轮迭代的计算量闸门。  

- 结合你的 4090D + Qwen2.5-7B 算一下  
你的 4090D 是 24GB：  
7B FP16 权重约 14~15GB。  
--gpu-memory-utilization 0.9 约允许用 21.6GB。  
剩下约 6~7GB 留给 KV Cache 和系统开销。  
Qwen2.5-7B 是 GQA 架构，每个 token 的 KV Cache 不算大，但如果你同时设置 --max-model-len 8192 和 --max-num-seqs 64，极端情况下 64 条请求都占满 8192 上下文，KV Cache 需求可能超过剩余显存。不过 vLLM 实际是按可用 Block 池动态分配的，不会一次性全预占，并发上限会被 KV Cache 池自然卡住。  

- 解释“重约 14~15GB”  
14~15GB 是 模型权重本身的静态显存占用，不是“一次推理请求的最大占用”，也不等于“整个推理服务只占 14~15GB”。  

1. 模型权重：14~15GB（只加载一次，所有请求共享）
Qwen2.5-7B FP16 的权重约 14~15GB。
vLLM 启动时把这部分一次性加载进 GPU 显存，之后不管来 1 个请求还是 64 个并发，权重都只有这一份，不会每个请求复制一份。  
2. 单条请求的 KV Cache：通常几十 MB 到几百 MB，长文本可能上 GB
推理时，每条请求根据输入+输出长度动态产生 KV Cache。
以 7B FP16 为例，每 token 的 KV Cache 大约几十 KB；如果你上下文几千 token，单条请求就是几百 MB；如果开到 32K/128K，单条就能吃掉好几 GB。  
 3. 中间激活值 + 系统/CUDA 开销
Prefill 长 Prompt：中间激活值（activations）会有瞬时尖峰，长度越大越明显。
CUDA 上下文、CUDA Graph、显存碎片、vLLM 元数据：通常也要占几 GB。  
4. vLLM 实际占用：按 gpu-memory-utilization 吃满预留池
你设置 --gpu-memory-utilization 0.9 时，24GB 的 4090D 上，vLLM 会按约 21.6GB 去规划：
14~15GB 权重；
剩余约 6~7GB 切成 KV Cache Block 池；
再预留激活/系统/碎片空间。
所以整个 vLLM 实例启动后，显存占用往往接近你设定的 0.9 比例，而不是只占 14~15GB。  



### listen是怎么做到同时处理多个tcp连接的
![alt text](image-20.png)  

listen() 本身不“同时处理多个连接”，它只做一件事：把监听 socket 标成被动监听状态，并让内核维护好等待 accept() 取走的连接队列。  
真正让多个 TCP 连接同时存在的，是 内核 TCP 协议栈 + 四元组隔离 + 多个独立 fd + 应用层并发模型（图里是 select + fork，现代常用 epoll + 线程池/异步）。  

1. 内核怎么区分“多个客户端连到同一个端口”？
服务端监听的 ip:port 只有一个，但内核不是靠端口区分连接，而是靠 TCP 四元组：

- 客户端 IP

- 客户端源端口

- 服务端 IP

- 服务端目的端口

比如都连 192.168.1.109:12345：

- 客户端 A：192.168.1.108:2240 -> 192.168.1.109:12345

- 客户端 B：192.168.1.108:2228 -> 192.168.1.109:12345

目的端口一样，但源端口不同，所以是两条完全独立的 TCP 连接。内核为每条连接维护独立的 struct sock、独立序列号、独立接收发送缓冲区、独立状态机。

2. listen() 做了什么？
listen(sock, backlog) 主要是：

- 把监听 socket 状态设为 LISTEN；

- 内核创建/管理两个队列：

    1）半连接队列（SYN_RCVD）：收到 SYN、回了 SYN+ACK，等最后 ACK；

    2）全连接队列（Accept 队列）：三次握手完成，状态 ESTABLISHED，等待应用层 accept() 取走；

- backlog 主要限制全连接队列长度（现代 Linux 内）。  

   所以多个客户端可以并发发起三次握手，内核并行处理，完成的连接排队等 accept()。  

3. accept() 为什么能分出多个连接？  
监听 sock 只是“迎宾员”，永远不直接收发数据。
每次 accept()，内核从全连接队列里取出一条已经完成的连接，返回一个新的文件描述符 conn_fd。

- A 连接对应 conn_fd_A；

- B 连接对应 conn_fd_B；

- 对 conn_fd_A 做 recv/send，只影响 A；对 conn_fd_B 操作，只影响 B。

- 关闭 conn_fd_A 不会影响 listen_fd，也不会影响 conn_fd_B。  
  所以你之前问“一个客户端关了，服务端监听端口是不是也关了？”——不会，关的只是那一条连接对应的新 fd。  

一句话：listen 只负责开门和让内核排队；多个连接能同时存在，靠的是内核按四元组为每条连接建独立状态 + accept 生成独立 fd + 应用层用 select/fork 或 epoll/线程池 并发处理。  

### listen负责让内核排队，那就是说不能一上来创tcp连接，那客户端发来的tcp连接请求连接不上，岂不是得不停重试  
不是“不能一上来创 TCP 连接”，而是 listen() 之后，内核已经替应用层把 TCP 连接建好了。accept() 只是应用层把已经建好的连接从队列里取出来。  

1. 没有 listen()：不是重试，是直接拒绝  
如果服务端没 listen，客户端发 SYN 过来，内核发现这个端口没有监听 socket，会直接回 RST。
客户端 connect() 立刻收到 ECONNREFUSED，不会不停重试。

2. 有 listen()：内核替应用完成三次握手  
调用 listen(fd, backlog) 后，监听 socket 进入 LISTEN 状态。之后：

- 客户端发 SYN；

- 服务端内核回 SYN+ACK；

- 客户端回 ACK；

- 内核把这条连接放进全连接队列（Accept 队列），状态 ESTABLISHED。  

到这里，TCP 连接已经建立了。 不需要应用层 accept() 参与。
accept() 只是把这个已建立连接的 fd 交给应用层去 recv/send。

所以不是“客户端请求连不上要重试”，而是：内核已经接住了，只是应用层还没来得及取走。

3. 什么时候客户端才会重试？
只有这些情况：

- SYN 包丢了；

- SYN+ACK 丢了；

- 队列满了导致内核丢弃/无法完成握手；

- 网络不可达/防火墙丢包。

这时客户端 connect() 会按 TCP 超时重传 SYN，而不是应用层手动重试。
如果端口没监听，是 RST，立即失败，不重传。  

一句话：listen() 之后内核已经代劳建立 TCP 连接并排队；accept() 只是应用层取货。没 listen 是 RST 直接拒，不是客户端不停重试；只有丢包或队列满才会触发 TCP 重传。  



### 帮我回忆下之前咨询你的大模型的层数的问题  
1. 层（Layer）是什么？
大模型不是只有一个注意力层，而是把多个相同的 Transformer Block 堆叠起来。
每一层通常包含：

- 多头自注意力（Attention）

- 前馈网络（FFN/MoE）

- 残差连接、LayerNorm

输入 Token 会从第 1 层一路穿过所有层，最后才输出预测。
所以“Layer 1、Layer 2”不是两次推理，而是同一次推理内部的不同加工阶段。

2. 每一层都有自己独立的 Q/K/V 权重
图里 Layer 1 和 Layer 2 各画了一组 Q、K、V，意思是：

- 每层都有自己独立的权重矩阵；

- 每层都会给当前 Token 计算该层自己的 Q、K、V；

- 层与层之间不共享这些注意力权重。

而“头（Head）”是同一层内部把隐藏维度切分成多个子空间；
“专家（Expert）”是 MoE 里 FFN 的独立子模块，和 Head 不是一回事。

3. 层数从哪里来？
层数在模型 config.json 里的 num_hidden_layers 固定，训练完就定死，推理部署时不能随便改。
例如：

- opt-125m：12 层，hidden=768；

- Qwen2.5-7B-Instruct：28 层，hidden=3584，28 个注意力头，4 个 KV 头（GQA）。

vLLM 启动时会读 config.json，用它计算每层 KV Cache 大小、显存块大小和显存池容量。

4. 层数为什么直接决定显存？
因为 Decode 阶段每生成一个新 Token，都要穿过所有层，每一层都会产生该层的 K 和 V，并且都要缓存。
所以 KV Cache 公式里必须乘层数：
![alt text](image-21.png)


5. 层数、头数、权重、KV Cache 的关系
层数：模型深度，决定权重规模，也决定 KV Cache 要乘多少层；

- 头数：层内注意力并行视角数；

- GQA/MQA：减少每层的 KV 头数，降低 KV Cache，但不减少层数；

- 权重：所有层的静态参数总和，启动加载一次，所有请求共享；

- KV Cache：每层、每个请求、每个 Token 动态生成，随并发和上下文长度膨胀。

6. 一句话回忆
层数是 Transformer Block 的堆叠数量，每层有独立的 Q/K/V 权重；一次推理要穿过所有层，每层都会生成并缓存 K/V，所以 KV Cache 必须乘层数。层数由 config.json 固定，vLLM 启动时读取它来算显存块；头数/专家则是层内或 FFN 的结构，不要和层数混淆。  


### 记得你之前提到过隐藏层  大概这样的名词  

你回忆的应该是这几个极易混淆的“隐藏”相关名词：隐藏层、隐藏层维度（hidden_size）、隐藏状态（hidden_states）、以及 FFN 中间层维度（intermediate_size）。

它们不是一回事，先把概念钉死：

1. 隐藏层（Hidden Layers）≠ 隐藏层维度（Hidden Size）
在 Transformer 里：

- 层数（num_hidden_layers）：模型堆叠了多少个 Transformer Block。比如 opt-125m 是 12 层，Qwen2.5-7B 是 28 层。这就是之前说的 Layer 1、Layer 2……

- 隐藏层维度（hidden_size / hidden_dim / 
d
m
o
d
e
l
d 
model
​
 ）：每一层里，每个 Token 用多长的向量表示。比如 opt-125m 是 768 维，Qwen2.5-7B 是 3584 维，之前举例的大模型是 4096 维。

通俗说：层数是“流水线有几道工序”；hidden_size 是“每道工序处理的零件有多宽”。

2. 隐藏状态（hidden_states）
当输入 Token 经过每一层加工后，得到的那个长度为 hidden_size 的浮点数组，就叫 hidden state。C++ 视角就是一个 float hidden[hidden_size]。

3. FFN 中间维度（intermediate_size）
Transformer Block 里，注意力后面接 FFN（前馈网络）。FFN 通常会先把 hidden_size 放大到一个更大的中间维度，再压回来。
例如：

- hidden_size = 4096

- intermediate_size = 11008 或更大

它和“隐藏层维度”不是一个数，但在 config.json 里也很关键，决定权重矩阵大小。

4. 多头的切分关系
之前聊过：

- hidden_size = 4096

- num_attention_heads = 32

- 每个头的维度 head_dim = hidden_size / num_attention_heads = 4096 / 32 = 128

GQA/MQA 里还会单独有：

- num_key_value_heads：KV 头数（比如 8 或 4），决定 KV Cache 大小。


5. 和显存/计算的关系
- hidden_size 决定每层线性变换矩阵的大小，权重显存和矩阵乘法计算量都与它平方相关。

- num_hidden_layers 决定模型深度，也决定 KV Cache 要乘多少层。

- head_dim 和 num_key_value_heads 决定每个 Token 的 KV Cache 大小。

- intermediate_size 决定 FFN 权重体积。

之前算 opt-125m：

- 12 层

- hidden_size = 768

- 每 Token KV Cache = 2 × 12 × 768 × 2字节 = 36,864 字节 = 36KB

- 16 Token/Block → 0.5625MB/Block

这里用的就是 num_hidden_layers 和 hidden_size，没有用 intermediate_size，因为 KV Cache 只和注意力层的 K/V 维度有关，不含 FFN 中间维度。

6. 一张表帮你对齐

|名词|	config 字段|	含义	|例子|
|---|---|---|---|
|隐藏层数	|num_hidden_layers|	Transformer Block 堆叠数量	|12 / 28|
|隐藏层维度	|hidden_size	|每层 Token 向量宽度	|768 / 3584 / 4096|
|隐藏状态	|运行时张量|	当前层的 Token 表示|	[batch, seq, hidden_size]
|FFN 中间维度|	intermediate_size|	前馈网络放大维度	|3072 / 11008|
|注意力头数	|num_attention_heads|	Q 头数量	|32|
|KV 头数	|num_key_value_heads	|GQA 的 K/V 头数量	|4 / 8|
|每头维度	|head_dim	|单个注意力头宽度	|128|  


一句话：你之前听到的“隐藏层”，多数时候其实指 hidden_size（隐藏层维度）；真正的“层数”叫 num_hidden_layers。搞清这两个，KV Cache 公式和 vLLM 显存计算就不会再混了。  


### 显存大小和隐藏维度有关系吗  

有关系，而且是强相关。但不能笼统地说“显存 = 隐藏维度 × 某个固定倍数”，因为显存实际由三笔账构成，隐藏维度对它们的影响方式不一样：

1. 静态权重显存：和 hidden_size 强相关，通常是平方级
Transformer 里大量权重矩阵都是 [hidden_size, hidden_size] 或 [hidden_size, intermediate_size]：

- 注意力的 Q/K/V/O 投影：矩阵大小约与 hidden_size² 成正比；

- FFN：权重约与 hidden_size × intermediate_size 成正比；

- Embedding / LM Head：约与 vocab_size × hidden_size 成正比；

- 层数再乘上去。

所以隐藏维度从 4096 涨到 8192，模型权重不是翻 2 倍，而是大约翻 4 倍（FFN 和层数也会同比例放大）。
这就是为什么大模型的权重显存，本质上是 hidden_size 和层数共同决定的。

2. KV Cache 显存：MHA 下直接与 hidden_size 相关，GQA 下部分解耦
KV Cache 每 Token 每层的大小：

2
×
n
u
m
_
k
v
_
h
e
a
d
s
×
h
e
a
d
_
d
i
m
×
d
t
y
p
e
_
s
i
z
e
2×num_kv_heads×head_dim×dtype_size
- MHA：num_kv_heads = num_heads，且 num_heads × head_dim = hidden_size，所以每 Token 每层 KV 直接和 hidden_size 成正比。
之前算 opt-125m：12 层 × hidden=768 → 每 Token 36KB，就是按这个来的。

- GQA / MQA：num_kv_heads 小于 num_heads，KV 维度变小了。
例如 Qwen2.5-7B：hidden_size=3584，heads=28，head_dim=128，kv_heads=4。
KV 维度是 4 × 128 = 512，不是 3584。此时 KV Cache 主要取决于 num_kv_heads × head_dim，和完整 hidden_size 不再是简单一一对应。

- 但 head_dim 本身通常由 hidden_size / num_heads 决定，所以隐藏维度仍然间接影响 KV Cache。

3. 激活值/中间张量显存：和 hidden_size、seq、batch 相关
Prefill 长 Prompt 时，中间激活值、注意力临时矩阵会瞬时增长，和 hidden_size × batch × seq_len 相关；FFN 还涉及 intermediate_size。这也是为什么长上下文 Prefill 会有显存尖峰。

4. 一个直观对比  

|模型	|hidden_size	|层数	|KV 头数	|每 Token KV Cache 量级|
|---|---|---|---|---|
|opt-125m	|768	|12	|MHA，等于头数	|约 36KB|
|Qwen2.5-7B	|3584|	28	|4（GQA）|	约 56KB

Qwen 的 hidden_size 大很多，层数也多，但用了 GQA，把 KV 头数压到 4，所以每 Token KV Cache 没有按 hidden_size 比例爆炸。

5. 对 vLLM 实战的影响
vLLM 启动时读 config.json：

   - hidden_size、num_hidden_layers、num_attention_heads、num_key_value_heads、head_dim、intermediate_size；

   - 用它们算每个 Block 的 KV Cache 大小；

   - 用 GPU 剩余显存切出 Block 池；

   - 用 hidden_size 算权重加载和矩阵乘法规模。

所以调 --gpu-memory-utilization、--max-model-len、--max-num-seqs 时，本质上都是在和 hidden_size、层数、KV 头数算出来的显存账单博弈。

***一句话：隐藏维度越大，权重显存和计算量通常平方级增长；KV Cache 在 MHA 下直接跟 hidden_size 走，在 GQA/MQA 下主要看 KV 头数和 head_dim，但隐藏维度仍通过 head_dim 和模型设计间接影响显存。***  


### 第一段，“很显然”后面这句话没太懂逻辑
![alt text](image-22.png)

1. 先明确“事件已经发生”是什么意思
这里的“事件”，指内核告诉你：某个 fd 已经就绪（可读、可写、有新连接可 accept）。

比如：

- 可读事件：内核接收缓冲区里真的有数据了；

- 可写事件：内核发送缓冲区有空间了；

- 新连接事件：全连接队列里有完成三次握手的连接了。

非阻塞 I/O 本身只负责一件事：调用时没数据就立刻返回 -1，并把 errno 设成 EAGAIN/EWOULDBLOCK，不让线程睡死。

2. “只有在事件已经发生的情况下操作非阻塞 I/O，才能提高效率”  
意思是：先用 I/O 复用（select/poll/epoll）或 SIGIO 等通知机制，等内核明确告诉你某个 fd 就绪了，你再去调非阻塞的 read/write/accept。

这时非阻塞 I/O 的意义是：

- 事件通知保证“来的基本都是有数据的 fd”，不会无脑空转；

- 非阻塞保证在读取过程中不会因为某个边界情况卡死整个事件循环；

- 一个线程可以管理成千上万个连接，效率才真正上来。

**一句话：非阻塞 I/O 本身只是“不卡线程”；只有先用 epoll/select/SIGIO 等到“就绪事件已经发生”，再去调非阻塞读写，才能避免空转、批量处理就绪 fd，真正把并发效率提起来。**


### 第2点这句话，我在想，事件已经发生，那这时候用阻塞和非阻塞岂不是没区别了，都是直接反返回了  
你的直觉在“只读一次、而且数据百分百就绪”这个极窄前提下，是对的：如果内核明确说“现在就有 100 字节可读”，你调一次阻塞 read(100) 和非阻塞 read(100)，都会立刻返回，看不出区别。

但在真实的高并发事件循环里，事件“就绪”只是一个瞬时提示，不是永久保证。用阻塞 I/O 会踩几个致命的坑：  
在 epoll/Reactor 里，通常不是读一次就完事，而是：  
![alt text](image-23.png)

- 非阻塞：最后一次 recv 发现缓冲区空了，立刻返回 EAGAIN，循环正常退出。

- 阻塞：最后一次读空后，recv 会直接睡死，把整个事件循环线程卡住。这个线程本来还要服务其他几千个连接，全被一个 fd 拖死了。

所以“事件发生”只保证至少一次读不会阻塞，不保证你循环读到底不阻塞。


### 非阻塞io通常必须搭配通知机制，和异步区别  

- 为什么“非阻塞 + 通知”不是异步？  
关键在于：通知的是什么事件，以及数据拷贝由谁完成。


|模型	|通知内容	|谁把数据从内核缓冲区搬到用户缓冲区|
|---|---|---|
|阻塞 I/O	|不通知，直接卡在 read	|用户线程调 read 完成|
|非阻塞 + epoll/select	|就绪事件：“fd 可读了”	|用户线程自己再调 read/recv 完成
非阻塞 + SIGIO	|就绪信号：“fd 有事件了”	|用户线程在信号处理函数里调 read 完成
|POSIX 异步 |I/O (aio_*)	完成事件：“读写已经完成”	|内核在后台完成|

### 前面那个tcp工作流程图，connect函数数阻塞还是非阻塞  

connect() 默认是阻塞的。  

1. 为什么图里的 connect() 是阻塞的？  
客户端没有用 select/poll/epoll，也没有把 socket 设为非阻塞，走的就是标准默认行为：

- connect() 发起 TCP 三次握手；

- 在握手完成（或失败/超时）之前，调用线程会被挂起；

- 握手成功后 connect() 返回 0，才能继续 send()。

所以图里客户端这条单连接流程，connect() 是阻塞等待建连结果的。
（阻塞的是用户线程，内核在后台处理 SYN/SYN-ACK/ACK。）


2. connect() 也可以非阻塞  
如果提前把 fd 设为非阻塞：

cpp
fcntl(fd, F_SETFL, O_NONBLOCK);
int ret = connect(fd, ...);
此时：

- 不一定立即成功；

- 通常返回 -1，且 errno == EINPROGRESS，表示“握手进行中”；

- 后续用 epoll/select 监听该 fd 的可写事件；

- 可写后再用 getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) 判断连接是否成功。  



3. 图里为什么服务端用了 select，客户端没写？  
图只是教学模型：

- 服务端要同时接多个客户端，所以用 select() **监听到达事件**，再 accept()、fork()；

- 客户端示例只演示一条连接，没必要上事件循环，所以用默认阻塞 connect() 最直观。

真实高并发客户端如果要同时发起大量连接，也会把 connect() 非阻塞化，交给 epoll 事件循环管理。

**一句话：图 8-2 默认语境下 connect() 是阻塞的；但 socket 可设非阻塞，此时 connect() 立即返回 EINPROGRESS，再通过 epoll 的可写事件确认连接完成。**



### 关于非阻塞和CPU  

把“非阻塞”和“释放 CPU”分开看：非阻塞并不等于释放 CPU；它只是不让当前线程睡死，而是立刻返回，让程序继续往下执行。

1. 非阻塞的真实含义  
对 listen_fd 设 O_NONBLOCK 后，调用 accept()：

- 队列里有连接：返回新 conn_fd；

- 队列为空：立刻返回 -1，errno == EAGAIN。

它不会像阻塞 accept() 那样把线程挂起等待。也就是说，非阻塞的直接效果是“调用立即返回、控制权回到用户代码”，而不是“释放 CPU 去干别的”。

2. 那 CPU 呢？  
- 如果你紧接着 while(true) accept() 空转，CPU 会被你烧满，这不叫释放 CPU。  

- 真正“释放 CPU、把线程挂起等待事件”的，是 select/poll/epoll_wait 这类 I/O 复用调用：没事件时线程睡眠，不占 CPU；有事件时内核唤醒它。
![alt text](image-24.png)

3. “继续往下一个函数执行”对不对？  
在“队列空了以后”这个语境下，对：非阻塞 accept() 返回 EAGAIN，你检查到后就 break，继续事件循环的下一个逻辑，而不是傻等。
但它不是“没连接也继续往下处理业务”，而是“没连接就退出 accept 循环，回去等下一次事件”。

4. 一句话  
非阻塞 = 不让线程睡死，立刻返回让你继续往下走；释放 CPU 是 epoll_wait/select 在没事件时阻塞睡眠干的活。非阻塞 accept 的意义是：有事件时把队列排空，排到空时立刻 EAGAIN 退出，防止最后一个空 accept 把整个事件循环卡死。



### 高性能网络编程模式---REACTOR模式（反应堆模式）  
![alt text](image-25.png)
1. 一句话理解 Reactor  
Reactor 就是“一个事件循环（主线程）专门盯所有 fd 等事件，一旦某个 fd 就绪，就把事件扔进队列；工作线程从队列取事件，去真正做 read / 业务处理 / write”。

核心思想：I/O 监听与业务处理解耦。


|角色	|职责	|不能干什么|
|---|---|---|
|主线程（I/O 处理单元 / Reactor）	|往 epoll 注册事件、epoll_wait 等事件、把就绪事件放进请求队列	|不做耗时业务、不阻塞在 read/write/业务计算上
|工作线程（逻辑单元 / Worker）|	从请求队列取事件，执行 read、处理请求、write，按需再注册写就绪事件|	不负责全局监听，不自己死等没就绪的 fd|

2. 书里的七步流程，翻译成 C++ 视角
- 注册读就绪事件：主线程把 socket 的 EPOLLIN 注册到 epoll 内核事件表。

- epoll_wait 等待：没事件时主线程睡眠，释放 CPU。

- 读就绪，入队：socket 有数据可读，epoll_wait 返回；主线程把该 fd 的可读事件放进请求队列。

- 工作线程唤醒：睡眠在请求队列上的某个 worker 被唤醒，调 read() 从 socket 读数据、处理客户请求；处理完如果发现需要发响应，就向 epoll 注册该 socket 的写就绪事件（EPOLLOUT）。

- 主线程等写就绪：继续 epoll_wait 等 socket 可写。

- 写就绪，入队：socket 发送缓冲区有空间，epoll_wait 返回；主线程把可写事件放进请求队列。

- 工作线程写结果：某个 worker 被唤醒，往 socket 写入处理结果。


3. 图 8-5 怎么读  
主线程：  
  循环 epoll_wait()  
        ↑ 注册读/写就绪事件  
        ↓ 插入就绪的事件  
    请求队列  
        ↓  
工作线程：  
  Read / Process / Write  
        ↓  
  再注册写就绪事件 → 回到 epoll_wait  

- 主线程只干两件事：注册/等待事件、把就绪事件塞进队列。

- 工作线程负责真实 I/O 和业务。

- 书底部专门说：不必区分“读工作线程”和“写工作线程”。同一个工作线程拿到可读事件就读+处理；拿到可写事件就写。事件类型决定动作。

4. 为什么它仍然是“同步 I/O”？  
因为：

- 主线程是 epoll_wait 阻塞等就绪事件；

- 真正的 read/write 和内核缓冲区→用户缓冲区数据拷贝，还是工作线程自己调系统调用完成；

- 所以它是 同步非阻塞 + I/O 多路复用，不是 POSIX 异步 I/O。

- 异步 I/O（Proactor）则是内核连数据拷贝都做完，通知“完成事件”。

一句话
**“Reactor 模式基于同步 I/O 多路复用（如 epoll）。主线程作为 I/O 处理单元，只负责监听和分发就绪事件，通过请求队列解耦给工作线程；工作线程负责真正的 read、业务处理和 write。事件按就绪通知，用户线程自己完成数据拷贝，因此属于同步 I/O 模型。工程实现上要保证 fd 非阻塞、accept/read 循环到 EAGAIN、写事件按需注册、队列有界并处理超时与背压。vLLM 的 HTTP 接入和自研 C++ 推理网关本质上都是这个模型。”**

**Reactor 让主线程只当“事件雷达”，工作线程当“业务打工人”；就绪事件入队，worker 读、算、写，再注册下一次事件，形成高并发闭环。**



### reactor.cpp的demo代码走读  


### 阻塞非阻塞说的是fd   异步同步说的是读写操作。这么理解可以吗  

方向非常接近，作为心智模型可以用，但严格表述还要稍微拧一下，否则容易被抠字眼。  

更准确的说法是：  

- 阻塞/非阻塞：说的是调用线程在发起 I/O 调用时的状态（睡不睡、是否立即返回）。实现上确实由 fd 属性（O_NONBLOCK）和系统调用语义决定，所以口语说“这个 fd 是阻塞/非阻塞的”没问题。

- 同步/异步：说的是I/O 操作怎么完成、结果怎么通知、数据谁搬。同步是通知“**就绪事件**”，用户线程自己 read/write 拷贝；异步是内核后台完成拷贝，通知“**完成事件**”。


一句话总结  
**阻塞/非阻塞看线程调用时睡不睡（常体现在 fd 的 O_NONBLOCK）；同步/异步看读写操作谁搬数据、通知的是就绪还是完成。**  
所以“非阻塞 + epoll”仍是同步 I/O；只有内核包办数据拷贝并通知完成，才是异步 I/O。



### 有一点没想通，如果是非阻塞的，比如accpet之后就return了，等IO事件就绪了，但是已经过了accept函数了，那还怎么处理。就拿connect为非阻塞的举例，connect调用时IO事件没就绪，然后就return了，等后面事件就绪，如何回到这个connect处理连接呢  

非阻塞 connect() 返回后，不会“等事件就绪再回到 connect 函数里继续执行”。connect() 这个函数调用已经彻底结束了，栈也弹了，不会恢复。  

所谓“后面事件就绪再处理”，是应用层事件循环根据 fd 状态，接着做 connect 的后续确认工作。也就是你自己维护一个状态机，不是函数自己续接。

一句话  
非阻塞 connect() 返回 EINPROGRESS 只是“连接已发起”；函数本身不会再恢复。后续靠 epoll 监听 EPOLLOUT，事件就绪后在事件循环里调用 getsockopt(SO_ERROR) 确认连接成功，再进入读写状态。所谓“回到 connect”，是回到事件循环处理这个 fd 的后续状态，不是回到原来的函数栈。


### 把fd注册到epoll等可写。这个等是怎么等的，我觉得还是得写一个while呀，然后可写之后处理业务
 一句话  
非阻塞 connect 后不是写 while 轮询那个 fd，而是把 fd 注册进 epoll；外层一个 while(true) { epoll_wait(...); for events... } 大循环，线程平时睡在 epoll_wait 上，内核等三次握手完成通知 EPOLLOUT，事件循环再 getsockopt(SO_ERROR) 确认，然后进入写请求/读响应业务。


### 正确写法里的while true，难道不是在一直反复执行里面的函数吗，这样难道不占用CPU吗  


一句话  
while(true) 不是忙循环；epoll_wait(-1) 在没事件时会把线程睡眠挂起，不占 CPU。只有事件到来才唤醒执行循环体。真正烧 CPU 的是“非阻塞调用立刻返回 + while 立刻重试”的忙轮询，而不是阻塞在 epoll_wait 上的事件循环。  

明白了，没就绪事件就一直卡在epoll wait了，不会疯狂while


### 高性能网络编程模式---PROACTOR模式（前摄器/主动器模式）  
![alt text](image-26.png)  


**Reactor 是“内核告诉你哪个 fd 就绪了，你自己去 read/write 搬数据”；Proactor 是“你告诉内核往哪读/写，内核在后台连数据搬运都干完，再通知你操作已完成”。**




1. Reactor vs Proactor 核心区别  

|对比维度	|Reactor（反应堆）	|Proactor（前摄器）|
|---|---|---|
|I/O 模型	|同步非阻塞 + I/O 多路复用（epoll/select）	|异步 I/O（POSIX AIO / IOCP / io_uring）
通知事件	|就绪事件（fd 可读/可写）	|完成事件（数据已读进用户缓冲区/已写完）
|谁搬数据	|用户线程自己调 read/write	|内核后台完成
|主线程职责	|epoll_wait 等事件，分发就绪事件|	注册异步读写请求；主线程继续干别的
|工作线程职责	|做真正的 read + 业务 + write	|只做业务逻辑、善后（数据已在内核准备好）
|对应典型	|Nginx、Redis、muduo、多数 C++ 网关	|Windows IOCP、Linux io_uring、POSIX AIO（教学/受限）


2. 书里 7 步流程拆解  
- 主线程调 aio_read：不是等数据，而是把“从 socket 读数据到用户缓冲区”这个任务交给内核，同时告诉内核缓冲区地址和完成通知方式（信号）。

- 主线程继续干别的：不会卡在 read 上。

- 内核读完后发信号：数据已经从内核缓冲区拷到用户缓冲区，通知“读完成”。

- 信号处理函数选工作线程处理请求：工作线程做业务处理（解析 HTTP/JSON 等）；处理完要发响应时，调 aio_write 把“用户缓冲区 → socket”的写任务交给内核，同样指定完成通知。

- 主线程继续干别的。

- 内核写完后发信号：数据已经从用户缓冲区写进 socket，通知“写完成”。

- 信号处理函数选工作线程善后：比如关闭 socket、回收资源。

所以工作线程不再亲自做 read/write 的系统调用搬运，只做纯业务和状态善后。

3. 图 8-6 的关键点  
图里主线程那边有一个 epoll_wait()，底部文字特意解释了：

- epoll_wait 只用来检测监听 socket 上的新连接事件（accept 新连接）；

- 已连接 socket 的读写事件，是通过 aio_read/aio_write 注册给内核的，由内核通过信号报告完成事件；

- 因此不能用 epoll_wait 去等连接 socket 的读写就绪。

也就是说：

- 新连接接入：还是靠 epoll 监听 listen_fd；

- 连接建立后的收发：交给异步 I/O，内核完成读写后通知信号处理函数。


总结：  
“Reactor 基于同步 I/O 多路复用，内核通知就绪事件，工作线程自己执行 read/write 和业务处理；Proactor 基于异步 I/O，应用提交读写请求并指定缓冲区，内核后台完成数据搬运后通知完成事件，工作线程只处理业务和善后。Linux 网络服务主流仍是 epoll + Reactor；POSIX AIO 对 socket 支持有限，现代 Proactor 更依赖 io_uring，Windows 则是 IOCP。在 vLLM 网关中，接入层仍是 Reactor 模型，GPU 推理同步计算通过多进程队列解耦。”  

一句话：Reactor 等“可以读了”然后自己读；Proactor 说“帮我读到这里，读完叫我”，内核连搬运一起干完再通知你——区别就在就绪/完成与数据搬运者。




## 并行策略与多 GPU 部署  

### Tensor Parallelism（张量并行）  
![alt text](image-27.png)  

不过先提醒一个书里的表述瑕疵，千万别被带偏：

- 截图第一句说“2 卡 TP 每张卡负责 40 层”，这其实说的是按层切分（更像流水线并行 PP）；

- 紧接着第二句“在每个注意力头和 MLP 层内部切分”，才是真正的 TP（张量并行）。  

1. 一句话理解 TP
不是把第 1～40 层放卡 A、41～80 层放卡 B，而是每一层里的矩阵计算，都由多张卡一起切着算，算完同步汇总。

比如一层里有个巨大的矩阵乘法：

Y
=
X
W
Y=XW
- 2 卡 TP 时，把权重矩阵 
W
W 按列或按行切成两半，卡 A 算一半，卡 B 算一半；

- 各自算出部分结果；

- 然后通过 AllReduce 把两边的部分结果加起来，得到完整输出，再传给下一层。

因此每一层都会发生一次通信。  

2. 切在哪里？
Transformer 每层主要两块：

- 多头注意力：按注意力头切。32 个头，2 卡 TP → 每卡 16 个头。

- MLP/FFN：按中间维度切。中间维度 11008，2 卡 TP → 每卡负责 5504 那一半矩阵。

这样每张卡的权重和计算量都减半。
对应 GQA 模型，注意 num_kv_heads 也要能被 TP 整除，或者 vLLM 做 KV 头复制。  


3. 为什么必须 AllReduce？
因为一个完整的矩阵乘法被拆成两半后，每张卡手里只有部分和：

Y=
Y
A
+
Y
B
Y=Y 
A
​
 +Y 
B
​
 
必须把两个部分和加起来，下一层拿到的才是正确完整的结果。
所以 TP 每层都要通信，通常是 AllReduce（或 AllGather/ReduceScatter 组合）。  


4. 为什么 TP 强烈依赖高速互联？
因为每层都通信，层数多（比如 80 层），通信次数是几十上百次。如果卡间带宽低、延迟高，GPU 算得再快也会卡在等数据。

- NVLink：卡间直连高速互联，几百 GB/s，非常适合 TP；

- PCIe：能用，但带宽是瓶颈，TP 扩展效率会下降；

- 跨机器网络（普通以太网/IB）：TP 一般不建议跨机，因为每层同步延迟太高；跨机一般用 PP/DP。

所以典型部署：TP 放在单机内部，PP 跨机器。  

5. 显存怎么变？
- 每张卡只存一半模型权重；

- 每张卡只负责一半注意力头/MLP 中间维度，所以对应的 KV Cache 也按头切分（通常减半）；

- 但每张卡仍要存部分激活值、通信缓冲、CUDA/系统开销。

例如 70B FP16 权重约 140GB：

- 2 卡 TP：每卡约 70GB 权重 + 对应 KV Cache/激活；

- 单张 80GB A100/H100 才放得下。

你 4090D 24G 跑 7B 单卡就够，不需要 TP；跑 70B 至少得多卡或量化。  

6. 加速比与通信开销
理想情况：2 卡 TP 单请求延迟接近减半（算力翻倍）；
现实：AllReduce 通信开销会吃掉一部分，所以不是严格 2 倍。卡越多，通信占比越高，扩展效率越容易下降。
它主要优化的是单次推理延迟和单卡装不下的问题；如果只是追求总吞吐，DP/多实例有时更划算。  


![alt text](image-28.png)  

8. 和其他并行一句话对比  

|并行	|怎么切|	通信	|场景|
|---|---|---|---|
|TP 张量并行|	层内矩阵/注意力头/MLP| 维度切	|每层 AllReduce，极高频	|单机多卡、NVLink
PP 流水线并行	|按层切，卡 A 前几层、卡 B 后几层	|只在层边界传激活，频率低	|跨机、模型超深
DP 数据并行|	模型复制多份，各处理不同请求|	无/少	|高吞吐、多实例
EP 专家并行|	MoE 专家分到不同卡	|All-to-All	|MoE 模型  

“TP 是层内切分：注意力头、MLP 中间维度分到多卡，每层通过 AllReduce 聚合部分和。它通信频繁，因此依赖 NVLink 等高速互联，适合单机多卡解决单卡装不下和降低单请求延迟；跨机通常用 PP/DP 而不是 TP。vLLM 里通过 --tensor-parallel-size 配置，底层由 NCCL 做集合通信。”

一句话：TP 是把每一层的大矩阵拆成多份让多卡同时算，再用 AllReduce 拼回去；它用高频通信换单卡装不下和计算加速，因此必须待在 NVLink 这种高速互联的单机里。  



### 前面聊的TP,其实就是在切模型的隐藏维度到两张卡上吗？  MLP 层指的什么  

#### 隐藏维度  
即 hidden_size。它和 Attention / FFN 的关系：  
- Attention：hidden_size 会被拆分成多头，通常满足
num_attention_heads × head_dim = hidden_size
（GQA/MQA/MLA 等变体会有不同投影方式，但残差流维度仍是 hidden_size）。

- FFN / MLP：先把 hidden_size 升维到 intermediate_size（常见约 4 倍），再降回 hidden_size。

- Embedding / LM Head：词表投影的输入或输出维度也是 hidden_size。

- LayerNorm：归一化的维度也是 hidden_size。


#### 拆解问题 1：TP 是在切隐藏维度吗？  

- 是，部分正确，但需要精确说明。  
- 在 Transformer 层中，主要有两个模块：Self-Attention 和 MLP/FFN。
- 对于 Attention：TP 切分 attention heads（num_attention_heads）。由于 hidden_size = num_heads * head_dim，按头切分实际上就是把投影矩阵的隐藏维度输出维度切分。对于 GQA，KV heads 也是切分/复制。  
- 对于 MLP/FFN：TP 切分中间维度（intermediate_size，通常比 hidden_size 大 2~4 倍，例如 4096 -> 11008）。它使用列并行 + 行并行（Megatron 风格），所以每张卡得到一半 intermediate_size，以及兼容的 hidden_size 切片，并在最后执行 AllReduce。  
- 所以“切隐藏维度”是简化的直觉，但准确的表述是：切 Attention heads（Attention 中的 hidden_size 切片）和 MLP intermediate dimension，每一层的权重被拆到不同卡上，算完用 AllReduce 合并，下一层拿到完整 hidden state（或按需保持切分/规约）。  


#### 拆解问题 2：MLP 层是什么？  
- Transformer 中，每个 block/layer 通常有：
  1. Self-Attention
  2. FFN / MLP（Feed-Forward Network / Multi-Layer Perceptron）
  3. Residual connections + LayerNorm  

- 在现代 LLM 中，MLP 通常是一个 3 矩阵结构（SwiGLU）：gate_proj、up_proj、down_proj。  
  1. 输入 hidden_size（例如 4096）
  2. 投影到 intermediate_size（例如 11008）用 gate/up（有时 fused gate_up_proj）
  3. 激活（SiLU/SwiGLU，elementwise gate * silu(gate)）
  4. 再投影回 hidden_size（down_proj）  

- 计算占比：对于 LLM 推理，MLP 参数量/计算量占比通常很大（约占层参数的 2/3，当 intermediate=4h 时；在 SwiGLU 3h 中约占 60~70%）。Attention 是 O(seq^2) 在 prefill 时，但逐 token 的权重读取上，MLP 是巨大的线性计算。  

- 在 TP 中，MLP 的 intermediate_size 被切分到多卡。具体：  
  1. 列并行：gate/up 权重按 intermediate dimension 切分。
  2. 每张卡计算自己那份 intermediate。
  3. 行并行：down_proj 按输入（intermediate）维度切分，因此每张卡从自己那份计算部分输出（hidden_size 完整），然后 AllReduce 求和。  


### 并发什么时候有用、什么时候反而添乱，以及服务器并发模式在协调什么。  

1. 并发不是万能药：看任务类型
书里先分了两种程序：

|类型	|特点	|并发有没有用
|---|---|---|
|计算密集型（CPU-bound）	|CPU 一直在算，几乎不等外部 I/O|	收益小，甚至更慢。多线程/多进程会引入上下文切换、锁竞争、缓存失效，把本来该算的时间花在调度上
I/O 密集型（I/O-bound）	|大量时间花在读写文件、数据库、网络等等待上	|收益很大。一个线程卡在 I/O 时让出 CPU，其他线程继续干活，CPU 利用率提升|  

注意这里的“CPU 计算速度远快于 I/O 速度”：如果单线程阻塞在 read() 等网络数据，CPU 就空转闲着；多线程/事件驱动可以让等待重叠起来。

但书里也补了一句关键限定：“除非所有线程都同时被 I/O 阻塞”。如果并发度开得太大，所有线程都卡在 I/O 上，CPU 还是没活干，反而增加内存和调度开销。  


一句话总结  
**计算密集型任务并发要谨慎，切换和竞争可能让性能变差；I/O 密集型任务并发才有显著收益，因为阻塞等待时让出 CPU。多进程/多线程是“实现手段”，Reactor、半同步/半异步、Leader/Followers 是“协调模式”；放到 AI Infra 里，就是 I/O 接入层用事件驱动高并发，GPU 计算层靠批处理和算子优化，两者解耦协作。**  



### 总参数约 35B，激活参数约 3B，解释下  

- 总参数 35B：模型里一共存了约 350 亿个参数（全部专家的静态权重）。
- 激活参数 3B：每生成一个 Token 时，真正参与计算的只有约 30 亿个参数。  

1. 用 C++ / 系统视角理解
可以把它想成一个巨大的 .so 动态库：
   - 35B 总参数 = 整个库文件里所有函数和数据的体积（全部 Expert 权重都占显存）；

   - 3B 激活参数 = 一次调用某个 Token 时，Router 只选中其中一部分专家和共享层，实际执行的计算路径只有约 3B 参数。  

2. 35B 和 3B 分别决定什么？

指标	|决定什么|	Infra 影响
|---|---|---|
总参数 35B	|模型容量、知识面、专家总库存	|显存占用：FP16 约 35B × 2 字节 ≈ 70GB；INT8 约 35GB；INT4 约 17.5GB
激活参数 3B|	每个 Token 的计算量 / 算力需求	|算力/速度：理论上接近 3B 稠密模型，所以单卡 96GB 能跑出可用生成速度  

3. 但千万别误解  
   ① 不是说显存只占 3B
权重全都要存进显存，35B 的 70GB 跑不掉。3B 只影响计算，不影响权重存放体积。

   ② 不是说 KV Cache 按 35B 算
KV Cache 取决于注意力层数、KV 头数、head_dim、上下文长度，不是总专家数。MoE 的专家主要在 FFN 层，不直接增加 KV Cache。日志里 NPU KV cache usage 只有 1.1%，是因为并发少、请求短，而且注意力结构本身未必很夸张。

   ③ 路由本身也有开销
虽然只激活 3B，但 Router、All-to-All 通信（专家并行时）、专家负载均衡、热点专家排队，都会成为新瓶颈。
如果某些专家被大量 Token 同时选中，其他专家闲着，就会“算力没吃满、延迟抖动”。  


### 是占70g显存吗？那后续profill和deocode新增的kv cache，是要基于70g再往上加吗  

对，思路基本正确，但要分成静态权重和动态增量两笔账。  


1. 35B 权重是不是约 70GB？  
按 FP16/BF16 粗略算：

35B×2 字节≈70GB
这是理论权重基线。实际还会略高一些，因为还有：

- embedding / lm_head（有时很大，且可能不量化）

- 共享专家、Router、LayerNorm 等小参数

- 对齐/封装开销

所以 96GB 的卡装一个 35B MoE 实例：

- 权重约 70GB 起步；

- 还要留激活值、CANN/驱动上下文、通信缓冲、显存碎片；

- 剩下约 20GB 左右才是 KV Cache 池的空间。

如果用 INT8/FP8/INT4 或 AWQ/GPTQ，权重会明显下降，KV Cache 空间更大。  


2. Prefill/Decode 的 KV Cache 是“基于 70GB 再往上加”吗？  
是额外加，但不是无限直接加，而是从预留的 KV Cache 池里动态分配。  
可以理解为：  
总显存=模型权重+KV Cache池+激活/临时张量+系统/框架开销  

   - 模型权重：启动时加载一次，所有请求共享，约 70GB 固定占用；

   - KV Cache：每条请求、每个 Token 动态新增，按 Block 从池子里分配；

   - 激活值：Prefill 长上下文时临时尖峰；Decode 时相对小；

   - 系统开销：CANN/CUDA 上下文、通信缓冲、显存碎片等。  

   vLLM 启动时会按 --gpu-memory-utilization 预留总比例，然后把剩余可用的显存切成一堆 KV Cache Block。之后请求来了就从池子拿块，请求结束就归还；池子不够时会抢占、排队或 OOM。  


3. 为什么日志里 KV Cache usage 只有 1.1%？  

   - NPU KV cache usage: 1.1% 通常是指：当前已使用的 KV Cache 块 / 已分配的 KV Cache 块池总量。

   - 不是“总显存只用了 1.1%”。总显存里那 70GB 权重已经吃掉了大部分。
并发只有 1~2 个请求、上下文又不长，所以 KV Cache 池里实际用到的块很少，显示 1.1% 很正常。  


4. 单卡 96GB 跑 35B-A3B 的账本示意

|项目|	粗略占用|
|---|---|
35B 权重（FP16）|	~70GB
框架/CANN/系统/通信缓冲|	数 GB
激活值峰值	|数 GB（Prefill 长上下文更高）
KV Cache 池	|剩余约 15~20GB 量级，具体看实现与配置
当前 KV Cache 实际使用	|1.1%，因为只有 1~2 个短请求

所以“96G 一张能跑”本质是：权重 70GB + 余量给 KV Cache/激活/系统，刚好够一个实例。  

一句话总结  
**70GB 是 35B FP16 权重的静态显存基线；Prefill/Decode 新增的 KV Cache 和激活值是在此之上、从剩余显存池里动态分配的。96GB 卡装完权重后只剩约二十GB级余量给 KV Cache/激活/系统；日志 KV cache usage 1.1% 只是当前用的块占池子的比例，不代表权重没占显存。**