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
#include <queue>
using namespace std;
class lruPolicy {
    
    public:

    vector<unsigned long long> lruVec;
    void hitUpdate(unsigned long long page_num) {
        for (int i = 0; i < lruVec.size(); i++) {
            if (lruVec[i] == page_num) {
                lruVec.erase(lruVec.begin() + i);
                lruVec.push_back(page_num);
                break;
            }
        }
    }
    void handler(vector<unsigned long long>& table, unsigned long long page_num, int np, int mode) {
        
        switch (mode) {
            case 0:// add
                lruVec.push_back(page_num);
                for (int i = 0; i < np; i++) {
                    if (table[i] == 0) {
                        table[i] = page_num;
                        break;
                    }
                }
                break;
            case 1: //kick  
                

                for (int i = 0; i < np; i++) {
                    if (table[i] == lruVec.front()) {
                        table[i] = page_num;
                        break;
                    }
                }
                lruVec.erase(lruVec.begin());
                lruVec.push_back(page_num);
                break;  
            }
    }
};
class fifoPolicy {
    
    public:

    queue<unsigned long long> faults;

    void handler(vector<unsigned long long>& table, unsigned long long page_num, int np, int mode) {
        unsigned long long popped;
        faults.push(page_num);
        switch (mode) {
            case 0:// add
                for (int i = 0; i < np; i++) {
                    if (table[i] == 0) {
                        table[i] = page_num;
                        break;
                    }
                }
                //table.push_back(page_num);
                break;
            case 1: //kick  
            popped = faults.front();
            faults.pop();
                for (int i = 0; i < np; i++) {
                    if (table[i] == popped) {
                        table[i] = page_num;
                        break;
                    }
                }
                break;    
        }
    }
};

class pageTable {
    fifoPolicy fifo;
    lruPolicy lru;

    public:
    
    vector<unsigned long long> table;

    void initializeTable(int np) {
        table.resize(np);
    }
    int checkTable(unsigned long long page_num, int np, int pp) {
        
        //checks if exists or not in table,
        for (int i = 0; i < np; i++) {
            if (table[i] == page_num) {
                if (pp == 1) {
                    lru.hitUpdate(page_num);
                }
                //printf("Hit with page num %llx\n", page_num);
                return 1;
            }
            else if (table[i] == 0) {
                
                faultHandler(page_num, np, pp, 0);
                //printf("Page Fault, table NOT full, adding to table\n");
                return 0;
            }
        }
        
        faultHandler(page_num, np, pp, 1);
        //printf("Page Fault, table full, kicking page from table\n");
        return 0;
    }

    private:
    void faultHandler(unsigned long long page_num, int np, int pp, int mode) {
        //mode 0:add, 1:kick
        switch (pp) {
            case 0: //fifo
                fifo.handler(table, page_num, np, mode);
                break;
            case 1: //lru
                lru.handler(table, page_num, np, mode);
                break;
            case 2: //clock
                //call class
                break;
            case 3: //lfu
                //call class
                break;
        }
    }
};



int main(int argc, char* argv[]) {
    pageTable pageTable;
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
    pageTable.initializeTable(np); //creates page table of size np.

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
        int memref = 1;
        int faultCount = 0;
        unsigned long long prev_page = 0;
        while(true) {
            
            
            if((ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, nullptr, &regs)) == -1) {
                
                if (errno != ESRCH)
                    perror("After GETREGS");
                break;
            }
		    //printf("RIP = %llx\n", regs.rip);
            page_num = regs.rip / page_size;
            //printf("page_num = %llx\n", page_num);
            if (pageTable.checkTable(page_num, np, pp) == 0) {
                faultCount++;
            }
            if (v == 1) {
                printf("[%d/%d]", memref, faultCount);
                if (q == 0) {
                        printf(" At :%llx", regs.rip);
                    }
                if (page_num != prev_page) {
                    printf("  Page: %llx", page_num);
                }
                printf("\n");
                
            } else {
                if (page_num != prev_page) {
                    printf("[%d/%d]", memref, faultCount);
                    if (q == 0) {
                        printf(" At :%llx", regs.rip);
                    }
                    printf("  Page: %llx", page_num);
                    printf("\n");
                }
            }
            
            prev_page = page_num;
            // Continue tracing to the next system call of the child process
            ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);
            memref++;
            pid_t who = wait(nullptr);
            if (errno)
                perror("After parent wait in loop");
            if (who == -1 || errno) break;
        }
        std::cout << "From Parent" << std::endl;

        double percentFaults = (double)faultCount/memref * 100;
        printf("Page Allocation: %d, RefCount %d, Page Faults: %d (%.4f%)\n", np, memref, faultCount, percentFaults);
    }
    
    return 0;
}

