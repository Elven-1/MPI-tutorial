# 使用Python實作MPI
雖然利用C語言實作MPI是最高效率的方式，但有大部分人接觸語言都以Python為主，因此本章節想要示範如何用Python實作MPI，但是必須提醒使用Python除了效率降低之外編譯器也較C and C++更加不穩定，需時常檢查其狀態

本程式使用 Python 的 **`mpi4py`** 與 **`NumPy`** 實作大量數據的圓周率 $\pi$並統計其中個數值總共有多少個，可以極大展示MPI的優勢
記得該指令大多不會預先安裝於Anaonda or Miniconda當中，需先執行`conda install -c conda-forge mpi4py numpy`來載入該函式庫

## 簡易程式想法
1. 我們知道該數值極多，所以可以先用Rank=0的CPU先行幫忙分類，之後再請各自領回其部分數值進行計算
2. 之後回傳數值再用其中一個任意CPU進行統整並且輸出

## 實戰教學
* 僅由 Rank 0 讀取本機的 pi_50m.txt 檔案，避免多個核心同時爭搶磁碟 I/O 資源，另外非Rank 0 部分電腦不允許其呼叫輸入指令 
* 將 5,000 萬個字元轉換為緊湊的整數陣列後，透過 np.array_split(pi_array, size) 依據啟動的核心總數（size）均分為若干個子區塊。
* 所有核心（包含 Rank 0 與 Rank 1）同步在各自記憶體內執行 np.bincount，統計手邊區塊中數字 0～9 各自出現的次數。
* 透過 World.Reduce(loco, glco, MPI.SUM, 1)，將所有核心的局部統計陣列進行平行加總，並直接將最終結果匯集至 Rank 1。
* 由 Rank 1 計算總耗時 $T_{\text{wall}}$與數字出現次數，並輸出統計表。
