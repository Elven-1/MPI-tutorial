from mpi4py import MPI
import numpy as np

World = MPI.COMM_WORLD
rk = World.Get_rank()
size = World.Get_size()
part = None

if rk == 0:
    with open('pi_50m.txt', 'r') as f:
        pi_st = f.read().strip()

    # 網路資料
    # 數字 0 ~ 9 的 ASCII 是 48~57，減去 48 就能轉成 0~9 的 NumPy 陣列
    pi_array = np.frombuffer(pi_st.encode('ascii'), dtype=np.uint8) - 48
    part = np.array_split(pi_array, size)

World.Barrier()

star = MPI.Wtime()
loda = World.scatter(part, root=0)
loco = np.bincount(loda, minlength=10).astype(int)
if rk == 1:
    glco = np.zeros(10, dtype=int) 
else:
    glco = None
World.Reduce(loco, glco, MPI.SUM, 1)
endti = MPI.Wtime()

if rk == 1:
    times = endti - star
    print(f"Using {size} Engines")
    for digit in range(10):
        tota = 50000000
        c = glco[digit]
        per = (c / tota) * 100
        print(f"數字 {digit} : {c:10,d} 次 ({per:.4f}%)")
    print("==============================")
    print(f"計算時間 : {times:.4f} 秒")
    print(f"速度: {tota / times / 1e6:.2f} * 10^6 word/sec")

