#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/errno.h>
#include <linux/ptrace.h>
#include <sys/user.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

class pageTable {
    using namespace std;

    public:
    int max_num_pages;
    int page_policy;
    vector<unsigned long long> table;
    int checkTable(unsigned long long mem_address) {
        //checks if exists or not in table, 
        ////if so pagefault and calls either add or kick method
        //////then return 0 (or change some value to dictate page fault)
        ////else
        //////then return 1
    }

    private:
    void addToPageTable(unsigned long long mem_address) {
        //add to page table
    }
    void kickFromTable(unsigned long long mem_address) {
        //kick out page from table using page replacement policy
    }


};

int main(int argc, char* argv[]) {
    long page_size = sysconf(_SC_PAGE_SIZE);
    unsigned long long page_num;
    if (argc < 2) {
        printf("Invalid input\n");
        return 1;
    }
    int pp;
    int np;
    int v = 0;
    int q = 0;
    int i = 1;
    int command;
    while (i < argc) {
        if (strcmp(argv[i], "-p") == 0) {
            if (strcmp(argv[i + 1], "fifo") == 0) {
                pp = 0;
            }
            if (strcmp(argv[i + 1], "lru") == 0) {
                pp = 1;
            }
            if (strcmp(argv[i + 1], "clock") == 0) {
                pp = 2;
            }
            if (strcmp(argv[i + 1], "lfu") == 0) {
                pp = 3;
            }
            i += 2;
        }
        if (strcmp(argv[i], "-n") == 0) {
            np = atoi(argv[i + 1]);
            i += 2;
        }
        if (strcmp(argv[i], "-v") == 0) {
            v = 1;
            i += 1;
        }
        if (strcmp(argv[i], "-q") == 0) {
            q = 1;
            i += 1;
        }
        else {
            command = i;
            break;
        }
    }
    printf("pp = %d, np = %d\n", pp, np);
    pid_t ch_pid = fork();
    if (ch_pid == 0) {
        // Tell parent to trace this process
        ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
        execvp(argv[command], &argv[command]);
	perror("execvp");
	_exit(1);
    } else {
        struct user_regs_struct regs;
        // Wait for the child to stop before starting to trace its system calls
        wait(nullptr);
        perror("After first wait in parent");
        ptrace((__ptrace_request) PTRACE_SETOPTIONS, ch_pid, nullptr, PTRACE_O_TRACESYSGOOD);
        perror("After PTRACE_SETOPTIONS");
        
        while(true) {
            
            
            if((ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, nullptr, &regs)) == -1) {
                
                if (errno != ESRCH)
                    perror("After GETREGS");
                break;
            }
		    printf("RIP = %llx\n", regs.rip);
            page_num = regs.rip / page_size;
            printf("page_num = %llx\n", page_num);
            
            // Continue tracing to the next system call of the child process
            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);

            pid_t who = wait(nullptr);
            if (errno)
                perror("After parent wait in loop");
            if (who == -1 || errno) break;
        }
        std::cout << "From Parent" << std::endl;
    }
    return 0;
}

