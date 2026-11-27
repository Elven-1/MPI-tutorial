#include <stdio.h>
#include <mpi.h>
int main(int argc, char** argv) {
        int rank, b;
        int a = 1;
        MPI_Init(&argc, &argv);
        MPI_Comm_rank(MPI_COMM_WORLD, &rank);
        MPI_Comm_size(MPI_COMM_WORLD, &b);
        int my_nu = rank+1;
        if(rank == 0){
                printf("My rank is %d. My number is %d\n",rank,my_nu);
                fflush (stdout);

                if(b>1){
                        MPI_Send(&a,1,MPI_INT,1,0,MPI_COMM_WORLD);
                }
        }
        else{
                MPI_Recv(&a,1,MPI_INT,rank - 1,0,MPI_COMM_WORLD,MPI_STATUS_IGNORE);
                printf("My rank is %d. My number is %d\n",rank,my_nu);
                fflush(stdout);
                if(rank < b-1){
                        MPI_Send(&a,1,MPI_INT,rank+1,0,MPI_COMM_WORLD);
                }
        }
        MPI_Finalize();
        return 0;
}
