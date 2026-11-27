#include <mpi.h>
#include <cstdio>
#include <vector>

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    long all_nu;
    if (rank == 0) {
        printf("請輸入數字數量：");
        fflush(stdout); 
        scanf("%ld", &all_nu);
    }
    MPI_Bcast(&all_nu, 1, MPI_LONG, 0, MPI_COMM_WORLD);
    
    int ve_size = all_nu / size;
    std::vector<int> takein(ve_size);
    const char* char7 = "level3.bin"; 

    if (rank == 1) {
        FILE* a = fopen(char7, "wb"); 
        std::vector<int> mem7(ve_size * size, 7); 
        fwrite(mem7.data(), sizeof(int), ve_size * size, a);
        fclose(a);
    }
    MPI_Barrier(MPI_COMM_WORLD);

    double star, end;

    MPI_Datatype n_type;
    MPI_File go;

    MPI_File_open(MPI_COMM_WORLD, char7, MPI_MODE_RDONLY, MPI_INFO_NULL, &go);
    MPI_Type_vector(ve_size, 1, size, MPI_INT, &n_type);
    MPI_Type_commit(&n_type);

    MPI_Offset dist = (MPI_Offset)rank * sizeof(int);


    MPI_File_set_view(go, dist, MPI_INT, n_type, "native", MPI_INFO_NULL);
    
    star = MPI_Wtime();
    MPI_File_read_all(go, takein.data(), ve_size, MPI_INT, MPI_STATUS_IGNORE);
    end = MPI_Wtime();

    MPI_Type_free(&n_type);

    double time = end - star;
    MPI_File_close(&go);
    
    printf("Rank %2d 時間: %f 秒\n",rank,time);
     fflush(stdout);

    MPI_Finalize();
    return 0;
}
