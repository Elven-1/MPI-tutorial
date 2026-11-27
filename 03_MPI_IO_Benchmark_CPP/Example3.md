# 03. MPI-IO 平行檔案讀寫實戰與效能基準測試 (Level 0 ~ Level 3)

## 導言：為什麼需要平行 I/O？

在大型科學計算與資料分析中，CPU 的計算速度往往非常快，真正的效能瓶頸常卡在**「所有核心同時搶著讀寫同一個大型檔案」**。如果讓數十個甚至數百個核心各自用傳統 C/C++ 的 `fopen` / `fread` 存取硬碟，不僅容易發生檔案鎖定衝突，頻繁的隨機磁碟尋道（Disk Seek）也會讓整體效能大幅下降。

MPI-IO 提供了不同層級的平行檔案存取策略。本專案透過 **$2 \times 2$ 對照實驗設計**，將「資料在檔案中的排列方式」與「核心之間的 I/O 協調模式」拆解成四個漸進層級（`level_0` 至 `level_3`）：

| 層級版本 | 資料切分方式 (Data Layout) | I/O 協調模式 (Access Mode) | 核心 MPI-IO 函式組合 | 形象比喻 |
| :--- | :--- | :--- | :--- | :--- |
| **`level_0`** | 連續區塊 (Contiguous) | 獨立讀取 (Independent) | `MPI_File_seek` + `MPI_File_read` | 每個人各自翻到書本的指定章節自己看 |
| **`level_1`** | 連續區塊 (Contiguous) | 集體讀取 (Collective) | `MPI_File_seek` + `MPI_File_read_all` | 大家約好同時翻到指定章節，統一協調讀取 |
| **`level_2`** | 交錯跨步 (Non-contiguous / Strided) | 獨立讀取 (Independent) | `MPI_Type_vector` + `MPI_File_set_view` + `MPI_File_read` | 每個人每隔 $N$ 行跳著挑字讀，各自向硬碟索取 |
| **`level_3`** | 交錯跨步 (Non-contiguous / Strided) | 集體讀取 (Collective) | `MPI_Type_vector` + `MPI_File_set_view` + `MPI_File_read_all` | 派幾位代表把整本書搬進記憶體，再把挑好的字分發給大家 |

---

## 一、 資料分布視覺化圖解：連續區塊 vs. 交錯跨步

假設二進位檔案內共有 $12$ 個整數 `[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]`，並啟動 `size = 4` 個核心（每個核心分配 `ve_size = 3` 個整數）：

* **連續區塊分布（`level_0` 與 `level_1`）**：將檔案大卸四塊，每人拿連續的一整段。
  * `Rank 0` 讀取：`[0, 1, 2]`（偏移量從第 $0$ 個整數開始）
  * `Rank 1` 讀取：`[3, 4, 5]`（偏移量從第 $3$ 個整數開始）
  * `Rank 2` 讀取：`[6, 7, 8]`（偏移量從第 $6$ 個整數開始）
  * `Rank 3` 讀取：`[9, 10, 11]`（偏移量從第 $9$ 個整數開始）

* **交錯跨步分布（`level_2` 與 `level_3`）**：像發撲克牌一樣輪流發放，每人每隔 `size = 4` 格拿一個數字。
  * `Rank 0` 讀取：`[0, 4, 8]`（起點為第 $0$ 格，步長為 $4$）
  * `Rank 1` 讀取：`[1, 5, 9]`（起點為第 $1$ 格，步長為 $4$）
  * `Rank 2` 讀取：`[2, 6, 10]`（起點為第 $2$ 格，步長為 $4$）
  * `Rank 3` 讀取：`[3, 7, 11]`（起點為第 $3$ 格，步長為 $4$）

---

## 二、 程式碼前半段詳解：四支程式共用的前置作業

這四支程式碼的前半段結構完全一致（僅輸出的 `.bin` 檔名不同），負責完成環境初始化、參數廣播與測試資料生成：

```cpp
long all_nu;
if (rank == 0) {
    printf("請輸入數字數量：");
    fflush(stdout); 
    scanf("%ld", &all_nu);
}
MPI_Bcast(&all_nu, 1, MPI_LONG, 0, MPI_COMM_WORLD);

int ve_size = all_nu / size;
std::vector<int> takein(ve_size);
```

1. **輸入與集體廣播（`MPI_Bcast`）**：在平行環境下，只有 `Rank 0` 能夠穩定接收鍵盤標準輸入（`scanf`）。讀入總數字量 `all_nu` 後，透過 `MPI_Bcast` 將這個 `MPI_LONG` 變數廣播給所有核心，確保大家知道總資料規模。
2. **使用 `std::vector` 動態配置記憶體**：每個核心需要讀取 `ve_size = all_nu / size` 個整數。這裡刻意使用 C++ 的 `std::vector<int>` 而非傳統靜態陣列 `int arr[...]`，是因為當測試資料達到上億筆（數 GB）時，靜態陣列會直接撐爆堆疊區（Stack Overflow），而 `std::vector` 會將資料配置在空間充裕的堆積區（Heap）。
3. **單一核心建檔與全域同步（`MPI_Barrier`）**：
   ```cpp
   if (rank == 1) {
       FILE* a = fopen(char7, "wb"); 
       std::vector<int> mem7(ve_size * size, 7); 
       fwrite(mem7.data(), sizeof(int), ve_size * size, a);
       fclose(a);
   }
   MPI_Barrier(MPI_COMM_WORLD);
   ```
   程式指派 `Rank 1` 以二進位寫入模式（`"wb"`）建立測試檔並填滿整數 `7`。緊接著的 **`MPI_Barrier(MPI_COMM_WORLD)` 非常關鍵**——它會強制所有其他核心在原地等待，直到 `Rank 1` 確實寫完並關閉檔案（`fclose`）後才同時放行，避免其他核心讀到尚未寫入完成的空檔案。
   *(註：由於程式碼指定由 `Rank 1` 建檔，執行時請務必使用 `-np 2` 以上的核心數，若用單核心 `-np 1` 會因不存在 `Rank 1` 而找不到檔案。)*

---

## 三、 程式碼後半段詳解：四種 MPI-IO 讀取實作差異

### 1. 連續區塊讀取：`level_0` vs. `level_1`

當每個核心要讀取的資料在硬碟上是連續排列時，只需要告訴 MPI「**從第幾個位元組（Byte）開始讀**」即可：

```cpp
MPI_File go;
MPI_Offset dist = rank * ve_size * sizeof(int);

MPI_File_open(MPI_COMM_WORLD, char7, MPI_MODE_RDONLY, MPI_INFO_NULL, &go);
MPI_File_seek(go, dist, MPI_SEEK_SET);

star = MPI_Wtime();
// level_0 使用獨立讀取：
MPI_File_read(go, takein.data(), ve_size, MPI_INT, MPI_STATUS_IGNORE);
// level_1 使用集體讀取：
// MPI_File_read_all(go, takein.data(), ve_size, MPI_INT, MPI_STATUS_IGNORE);
end = MPI_Wtime();
```

* **`MPI_File_open`**：這是一個集體呼叫（Collective Call），`MPI_COMM_WORLD` 內的所有核心必須一起打開同一個檔案 `go`，模式設為唯讀（`MPI_MODE_RDONLY`）。
* **位元組偏移量計算（`MPI_Offset`）**：每個 `int` 佔 `sizeof(int)`（$4$ Bytes），第 `rank` 個核心前面總共有 `rank * ve_size` 個整數，因此起始位元組位置為 `rank * ve_size * sizeof(int)`。使用 $64$ 位元整數型態 `MPI_Offset` 是為了防止當檔案超過 $2\text{ GB}$ 時，一般 $32$ 位元 `int` 發生溢位（Overflow）。
* **`MPI_File_seek(..., MPI_SEEK_SET)`**：將每個核心各自的「獨立檔案指標（Individual File Pointer）」從檔案開頭（`MPI_SEEK_SET`）精準移動到 `dist` 的位置。
* **`MPI_File_read`（`level_0`）vs. `MPI_File_read_all`（`level_1`）**：
  * `MPI_File_read` 是**獨立 I/O**：各核心移動指標後，互不通知、各自直接向作業系統發出讀取請求，誰先讀完誰就先結束。
  * `MPI_File_read_all` 是**集體 I/O**：雖然呼叫參數一模一樣，但底層會進行跨核心協調與同步，將相鄰的讀取請求合併優化，因此所有核心會幾乎在同一時間完成讀取。

---

### 2. 非連續交錯讀取：`level_2` vs. `level_3`

如果資料是交錯分布的，用 `MPI_File_seek` 每次只讀 $1$ 個整數就要重新 `seek` 一次，迴圈跑上千萬次會讓硬碟效能徹底癱瘓。正確做法是透過 **MPI 衍生資料型態（Derived Datatype）** 與 **檔案視圖（File View）**，讓 MPI 一次性幫你把跨步資料抓進來：

```cpp
MPI_Datatype ntype;
MPI_File go;
MPI_File_open(MPI_COMM_WORLD, char7, MPI_MODE_RDONLY, MPI_INFO_NULL, &go);

// 步驟 A：定義跨步資料型態
MPI_Type_vector(ve_size, 1, size, MPI_INT, &ntype);
MPI_Type_commit(&ntype);

// 步驟 B：設定每個核心專屬的檔案視圖
MPI_Offset dist = (MPI_Offset)rank * sizeof(int);
MPI_File_set_view(go, dist, MPI_INT, ntype, "native", MPI_INFO_NULL);

// 步驟 C：執行讀取與計時
star = MPI_Wtime();
// level_2 使用獨立讀取：
MPI_File_read(go, takein.data(), ve_size, MPI_INT, MPI_STATUS_IGNORE);
// level_3 使用集體讀取：
// MPI_File_read_all(go, takein.data(), ve_size, MPI_INT, MPI_STATUS_IGNORE);
end = MPI_Wtime();

MPI_Type_free(&ntype);
MPI_File_close(&go);
```

#### 關鍵 API 參數深度解析

1. **`MPI_Type_vector(ve_size, 1, size, MPI_INT, &ntype)`**：用來打造「每隔固定距離取一段資料」的模板。
   * `count = ve_size`：總共要抓取 `ve_size` 個資料區塊。
   * `blocklength = 1`：每個資料區塊裡包含 $1$ 個連續元素。
   * `stride = size`：從這一個區塊的起點到下一個區塊的起點，中間要跨越 `size` 個元素（即跳過其他核心的資料）。
   * `oldtype = MPI_INT`：基礎資料型態為整數。
   * 建立完成後必須呼叫 `MPI_Type_commit(&ntype)` 向 MPI 系統註冊，程式結束前則需用 `MPI_Type_free(&ntype)` 釋放記憶體。

2. **`MPI_File_set_view(go, dist, MPI_INT, ntype, "native", MPI_INFO_NULL)`**：這是 MPI-IO 最強大的功能，相當於幫每個核心戴上一副「濾鏡」，把屬於別人的資料全部遮蔽掉。
   * `disp = (MPI_Offset)rank * sizeof(int)`：設定視圖的**起始位移**。因為大家是輪流取數，`Rank 0` 從第 $0$ 個整數開始，`Rank 1` 從第 $1$ 個整數（第 $4$ Byte）開始，以此類推。
   * `etype = MPI_INT`：基本元素單位（Elementary Type），決定後續讀寫計數的最小單位。
   * `filetype = ntype`：套用剛剛建立的跨步模板。設定好之後，在該核心的眼中，檔案裡原本分散的 `ve_size` 個整數就會自動拼接成一段連續的資料流，因此下一步直接呼叫 `MPI_File_read(..., ve_size, MPI_INT, ...)` 就能一次全部讀進 `takein` 陣列裡。
   * `datarep = "native"`：資料表示法，`"native"` 代表直接依照本機硬體的二進位格式儲存，不做額外跨平台編碼轉換，讀寫速度最快。

3. **`MPI_File_read`（`level_2`）vs. `MPI_File_read_all`（`level_3`）**：
   * **`level_2`（獨立跨步讀取）**：每個核心拿著自己的 `ntype` 濾鏡，各自向硬碟發出大量零碎的跳躍式讀取請求。
   * **`level_3`（集體跨步讀取 / Two-phase I/O）**：底層會自動啟動「兩階段 I/O 演算法」。第一階段先指派少數核心（Aggregator）把檔案中一大塊連續區域完整讀進記憶體緩衝區；第二階段再透過 `MPI_Send` / `MPI_Recv` 在記憶體內部把交錯的數字重新洗牌、分發給對應的核心。

---

## 四、 編譯與執行方式

在 Linux / WSL 終端機中，使用 `mpicxx` 編譯這四支程式：

```bash
mpicxx -O2 -o level_0 level_0.cpp
mpicxx -O2 -o level_1 level_1.cpp
mpicxx -O2 -o level_2 level_2.cpp
mpicxx -O2 -o level_3 level_3.cpp
```

執行時建議指定核心數為 $8$ 或 $16$，並在程式提示時輸入**核心數的整數倍**（確保 `all_nu / size` 能整除，例如輸入 `16000000`）：

```bash
mpirun --oversubscribe -np 16 ./level_0
```

---

## 五、 實測數據與效能分析（WSL 單機 vs. 課本理論）

### 1. 實驗環境與防當機警告

* **測試環境**：單機 Windows WSL2（Linux 子系統，預設記憶體上限 $8\text{ GB}$）、本地端 SSD 硬碟。
* **防當機警告**：執行 `level_3` 時，MPI 底層會配置額外的資料聚合緩衝區（Aggregation Buffer）。在 $8\text{ GB}$ RAM 的 WSL 環境下，測試資料量**請勿超過 $3.2 \times 10^7$ 個整數（約 $123\text{ MB}$）**，否則會耗盡記憶體並遭 Linux 系統強制終止（`Killed`）。

---

### 2. 實驗一：連續資料讀取（`level_0` vs. `level_1`，固定 $16$ 核心）

| 資料長度 (`int` 數量) | 檔案大小 | `level_0` 平均耗時 (獨立) | `level_1` 平均耗時 (集體) | 關鍵現象觀察 |
| :--- | :--- | :--- | :--- | :--- |
| $1.28 \times 10^8$ | $489\text{ MB}$ | **$0.0356$ 秒** | $0.0894$ 秒 | 檔案倍增，耗時呈線性倍增 |
| $2.56 \times 10^8$ | $1\text{ GB}$ | **$0.0663$ 秒** | $0.1844$ 秒 | `level_0` 速度約為 `level_1` 的 $2.7$ 倍 |
| $5.12 \times 10^8$ | $2\text{ GB}$ | **$0.1333$ 秒** | $0.3891$ 秒 | $2\text{ GB}$ 以內皆維持穩定線性成長 |
| $1.024 \times 10^9$ | $4\text{ GB}$ | **$0.9913$ 秒** | $7.8921$ 秒 | **突破記憶體瓶頸**，耗時呈非線性暴增 |

* **現象解析 1（為何獨立讀取反而比集體讀取快？）**：
  * **同步成本大於讀取效益**：在 `level_1` 中，所有核心必須互相確認進度（實測可見 16 個 Rank 的完成時間幾乎完全一致，而 `level_0` 則各自參差不齊），這筆跨核心溝通成本在單機環境下遠高於直接讀取的開銷。
  * **現代 SSD 與作業系統快取優勢**：單機 NVMe SSD 吞吐量極高，且檔案剛寫入時仍留在作業系統的 Page Cache 中，`level_0` 直接各自讀取並未觸及硬碟 IOPS 上限，因此直接勝出。
* **現象解析 2（為何 $4\text{ GB}$ 時速度雪崩式下滑？）**：
  * 當檔案達到 $4\text{ GB}$ 時，加上 WSL 系統開銷與 MPI 緩衝區，已超過實體可用記憶體上限。作業系統被迫啟動虛擬記憶體交換（Swap），將資料頻繁搬移至硬碟，導致 `level_1` 耗時從 $0.38$ 秒暴增至 $7.89$ 秒。

---

### 3. 實驗二：非連續交錯讀取（`level_2` vs. `level_3`，比較 $n=16$ 與 $n=8$ 核心）

| 資料長度 (`int` 數量) | 檔案大小 | `level_2` ($n=16$) | `level_3` ($n=16$) | `level_3` ($n=8$) | 關鍵現象觀察 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| $1.00 \times 10^6$ | $3.9\text{ MB}$ | **$0.0069$ 秒** | $0.5316$ 秒 | $0.3585$ 秒 | 跨核心重組的固定開銷極為明顯 |
| $2.00 \times 10^6$ | $7.7\text{ MB}$ | **$0.0156$ 秒** | $1.2922$ 秒 | $0.7957$ 秒 | 檔案倍增，耗時約呈倍數成長 |
| $3.20 \times 10^7$ | $123\text{ MB}$ | **$0.2710$ 秒** | $71.5143$ 秒 | $25.4062$ 秒 | `level_3` 觸發記憶體交換且嚴重壅塞 |
| $1.28 \times 10^8$ | $489\text{ MB}$ | 可正常完成 | **記憶體不足當機** | — | 超出 WSL $8\text{ GB}$ 記憶體上限被系統強制關閉 |

* **現象解析 1（Two-phase I/O 的記憶體代價）**：
  * `level_2` 讓每個核心直接依步長（Stride）向系統索取資料，記憶體需求極低；而 `level_3` 為了優化傳統硬碟的隨機讀取，底層會指派特定聚合器（Aggregator）先將整塊資料搬進記憶體，再透過 `MPI_Send` / `MPI_Recv` 重新分發給各核心。在 WSL 有限的記憶體空間下，預載緩衝區與通訊暫存區迅速塞爆 RAM，導致 $123\text{ MB}$ 時效能劇降、$489\text{ MB}$ 時直接觸發 OOM（Out of Memory）。
* **現象解析 2（通訊壅塞 Congestion：$n=16$ 比 $n=8$ 更慢）**：
  * 觀察 `level_3` 在 $123\text{ MB}$ 的表現：**$8$ 核心耗時 $25.4$ 秒，$16$ 核心卻暴增至 $71.5$ 秒**。在單一電腦上增加核心數並不會增加硬碟頻寬與記憶體通道，反而讓參與資料重組與溝通的核心數翻倍，造成嚴重的記憶體頻寬爭搶與通訊壅塞。

---

## 六、 總結：從語法實作邁向效能調校

1. **硬體架構決定優化價值**：在傳統機械硬碟（HDD）或大型分散式叢集（如 Lustre / GPFS 平行檔案系統）中，跨節點網路與磁碟尋道時間極高，`level_1` 與 `level_3` 的「集中讀取再分發」能大幅減少硬碟隨機存取次數，展現壓倒性優勢。
2. **單機模擬的限制**：在具備高速 SSD 且所有核心共用同一塊記憶體與硬碟的個人電腦上，硬碟讀取不再是瓶頸，反而是**記憶體容量**與**核心間通訊開銷**主導了最終效能。理解這層硬體差異，正是學習平行計算時最寶貴的實戰經驗。