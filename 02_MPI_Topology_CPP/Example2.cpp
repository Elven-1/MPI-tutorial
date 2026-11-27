#include <mpi.h>
#include <iostream>
#include <vector>
#include <stdio.h>

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);

    int wsize, wrank;
    MPI_Comm_rank(MPI_COMM_WORLD, &wrank);
    MPI_Comm_size(MPI_COMM_WORLD, &wsize);

    const int num_dims = 4;
    if (wsize != 16) {
        if (wrank == 0) {
            fprintf(stderr, "注意：我們要16核心\n");
        }
        MPI_Finalize();
        return 1;
    }

    int dims[num_dims] = {2, 2, 2, 2}; // 每個dimension 為2
    int periods[num_dims] = {0, 0, 0, 0}; // 0 非週期性

    MPI_Comm comm_4d; //開始新的變數區

    MPI_Cart_create(MPI_COMM_WORLD, num_dims, dims, periods,0, &comm_4d);


    int cart_coords[num_dims];

    // 取得4d空間中的座標
    MPI_Cart_coords(comm_4d, wrank, num_dims, cart_coords);

    int remain_dims[4] = {1, 1, 1, 0};
    MPI_Comm comm_3d; // 新的3d區域
    MPI_Cart_sub(comm_4d, remain_dims, &comm_3d);
    int rank_3d;
    int coords_3d[3];
    MPI_Comm_rank(comm_3d, &rank_3d);
    MPI_Cart_coords(comm_3d, rank_3d, 3, coords_3d);
    printf("World Rank %d: 4D(%d,%d,%d,%d) 變成新的3d Rank %d, 座標(%d,%d,%d)\n",
       wrank, 
       cart_coords[0], cart_coords[1], cart_coords[2], cart_coords[3],
       rank_3d, 
       coords_3d[0], coords_3d[1], coords_3d[2]);
    if (comm_3d != MPI_COMM_NULL) MPI_Comm_free(&comm_3d);
    if (comm_4d != MPI_COMM_NULL) MPI_Comm_free(&comm_4d);
    MPI_Finalize();

    return 0;
}