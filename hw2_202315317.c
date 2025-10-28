#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <ctype.h> // for isspace()


int isPrime(long n) {
    if (n < 2) return 0;
    if (n == 2) return 1;
    if ((n & 1L) == 0L) return 0;
    for (long d = 3; d * d <= n; d += 2) {
        if (n % d == 0) return 0;
    }
    return 1;
}


void child_task(const char *filename, off_t start_offset, off_t end_offset) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        perror("fopen in child");
        exit(1);
    }

 
    if (fseek(fp, start_offset, SEEK_SET) != 0) {
        perror("fseek in child");
        fclose(fp);
        exit(1);
    }

    long prime_count = 0;
    char buffer[100]; 
    off_t current_pos = start_offset;

    while (current_pos < end_offset && fscanf(fp, "%99s", buffer) == 1) {
        current_pos = ftell(fp);
        if (current_pos > end_offset) break;

        int num = atoi(buffer);
        if (isPrime((long)num)) prime_count++;
        current_pos = ftell(fp);
    }

    fclose(fp);

    printf("[child %d] offset [%ld, %ld) primes=%ld\n",
           getpid(), (long)start_offset, (long)end_offset, prime_count);

    exit(0);
}

int main(int argc, char *argv[]) {
   
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <filename> <num_processes>\n", argv[0]);
        return 1;
    }

    const char *filename = argv[1];
    int num_processes = atoi(argv[2]);

    if (num_processes <= 0) {
        fprintf(stderr, "Number of processes must be positive.\n");
        return 1;
    }

   
    struct stat st;
    if (stat(filename, &st) == -1) {
        perror("stat");
        return 1;
    }
    off_t total_size = st.st_size;

  
    off_t *offsets = malloc((num_processes + 1) * sizeof(off_t));
    if (offsets == NULL) {
        perror("malloc");
        return 1;
    }

    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        perror("fopen in parent");
        free(offsets);
        return 1;
    }

    offsets[0] = 0;
    long basic_chunk_size = total_size / num_processes;

    for (int i = 1; i <= num_processes; i++) {
        if (i == num_processes) {
            offsets[i] = total_size;
        } else {
            off_t boundary = i * basic_chunk_size;

            if (fseek(fp, boundary, SEEK_SET) != 0) {
                perror("fseek for boundary");
                break;
            }

            int c;
            while ((c = fgetc(fp)) != EOF && !isspace(c)) { }

            offsets[i] = ftell(fp);

            if (c == EOF || offsets[i] >= total_size) {
                offsets[i] = total_size;
                num_processes = i;
                break;
            }
        }
    }
    fclose(fp);

  
    pid_t *pids = malloc(num_processes * sizeof(pid_t));
    if (pids == NULL) {
        perror("malloc for pids");
        free(offsets);
        return 1;
    }

    for (int i = 0; i < num_processes; i++) {
        pids[i] = fork();

        if (pids[i] < 0) {
            perror("fork");
            break;
        } else if (pids[i] == 0) {
            child_task(filename, offsets[i], offsets[i + 1]);
        }
        
    }

    
    for (int i = 0; i < num_processes; i++) {
        int status;
        wait(&status);
    }

    printf("[parent %d] found the number of all prime numbers\n", getpid());

    free(offsets);
    free(pids);

    return 0;
}
