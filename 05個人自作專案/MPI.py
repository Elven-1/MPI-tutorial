import numpy as np
from scipy.integrate import solve_ivp
from scipy.optimize import fsolve
import mpi4py.MPI as mpi

World = mpi.COMM_WORLD
rk = World.Get_rank()
def H_func(u, t):
    z1 = u[0] + 1j * u[1]
    z2 = u[2] + 1j * u[3]
    f1 = 4 * (z1**2 * z2 + z1 * z2) - 3 * z2
    f2 = z2**2 - 2 * z1 + 1
    g1 = z1**3 - 1
    g2 = z2**2 - 1
    H1 = (1 - t) * f1 + t * g1
    H2 = (1 - t) * f2 + t * g2
    return np.array([H1.real, H1.imag, H2.real, H2.imag])

def t_der(t, u):
    delta = 1e-6
    dH_dt = (H_func(u, t + delta) - H_func(u, t)) / delta
    # Find Jacobian
    J = np.zeros((4, 4))
    for i in range(4):
        u_eps = u.copy()
        u_eps[i] += delta
        J[:, i] = (H_func(u_eps, t) - H_func(u_eps, t)) / delta 
        J[:, i] = (H_func(u_eps, t) - H_func(u, t)) / delta

    try:
        du_dt, _, _, _ = np.linalg.lstsq(J, -dH_dt, rcond=1e-6)
    except Exception:
        du_dt = np.zeros_like(u)
    return du_dt

w1 = 1.0 + 0j
w2 = -0.5 + np.sqrt(3)/2 * 1j
w3 = -0.5 - np.sqrt(3)/2 * 1j
all_star = [(w1, 1), (w1, -1), (w2, 1), (w2, -1), (w3, 1), (w3, -1)]
result=None
World.Barrier() 
star = mpi.Wtime()
for idx, (z1_start, z2_start) in enumerate(all_star):
    if rk == idx:
        u_start = np.array([z1_start.real, z1_start.imag, z2_start.real, z2_start.imag])
    # RK45 從 t=1 到 t=0
        sol = solve_ivp(t_der, [1.0, 0.0], u_start, method='RK45', rtol=1e-5)
        u_rk_end = sol.y[:, -1]
    
        if np.any(np.abs(u_rk_end) > 50):
            result = f"路徑{rk+1}:終點發散至無窮遠"
        else:
            final_u = fsolve(H_func, u_rk_end, args=(0.0,))
            z1_final = final_u[0] + 1j * final_u[1]
            z2_final = final_u[2] + 1j * final_u[3]
            result = f"z1= {z1_final.real:.4f} + ({z1_final.imag:.4f})i, z2 = {z2_final.real:.4f} +({z2_final.imag:.4f})i"

all = World.gather(result, root=0)
World.Barrier() 
endti = mpi.Wtime()
if rk == 0:
    times = endti - star
    print("Answer")
    for i in all:
        print(i)
    print(f"費時{times:.6f}")
