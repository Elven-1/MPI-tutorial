## 學習路線與程式目錄 (Roadmap)

本專案按照學習曲線分為三個階段，建議依序閱讀與實作：

| 階段 | 主題與語言 | 核心 MPI 函式 | 學習目標 |
| :--- | :--- | :--- | :--- |
| **[01. 基礎入門](./01_MPI_Basics_C/)** | C 語言點對點通訊 | `MPI_Init`, `MPI_Send`, `MPI_Recv` | 理解 SPMD 架構與阻塞式通訊時序控制 |
| **[02. 進階結構](./02_MPI_Topology_CPP/)** | C++ 虛擬拓撲架構 | `MPI_Cart_create`, `MPI_Cart_sub` | 掌握高維度網格座標映射與子通訊器切分 |
| **[03. 效能實戰](./03_MPI_IO_Benchmark_CPP/)** | C++ 平行檔案讀寫 | `MPI_File_set_view`, `MPI_File_read_all` | 比較連續/非連續資料與獨立/集體 I/O 的讀寫效能 |