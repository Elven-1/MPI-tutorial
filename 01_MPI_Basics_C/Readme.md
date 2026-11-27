## 01. 循序報數（點對點阻塞通訊示範）

### 程式概念
在平行計算中，所有 Process 預設為同時執行，`printf` 的輸出順序因為先到先贏關係通常無法預測，本做法透過 `MPI_Send` 與 `MPI_Recv` 建立一個簡單的「接力傳遞（Token Passing）」機制，強制各個 Process 依照 Rank 編號依序輸出結果。

### 關鍵機制說明
1. **阻塞式接收 (`MPI_Recv`)**：除了 `Rank 0` 以外，所有 Process 都會在 `MPI_Recv` 處暫停等待，直到收到前一個 Process (`rank - 1`) 傳來的變數 `a` 才會繼續往下執行。
2. **邊界條件檢查**：透過 `if (b > 1)` 與 `if (rank < b - 1)` 處理單核心執行與最後一個 Process 的情況，避免向無效的目標發送訊息。
3. **強制輸出緩衝區 (`fflush(stdout)`)**：確保每個 Process 在傳遞接力棒給下一位之前，自己的輸出已經確實顯示在終端機上。

### 編譯與執行
```bash
mpicxx -o token_ring token_ring.cpp
mpirun -np 4 ./token_ring