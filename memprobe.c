#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile size_t sink;
static uint64_t now_ns(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) abort();
    return (uint64_t)t.tv_sec * 1000000000ULL + (uint64_t)t.tv_nsec;
}
static void *alloc64(size_t n) {
    void *p = NULL;
    if (posix_memalign(&p, 64, n)) { fprintf(stderr,"allocation failed\n"); exit(1); }
    return p;
}
static uint64_t rnd(uint64_t *s) {
    *s ^= *s << 13; *s ^= *s >> 7; *s ^= *s << 17; return *s;
}
static size_t argnum(const char *s) {
    char *end;
    errno = 0;
    unsigned long long val = strtoull(s,&end,10);
    if (errno || *end || end == s || !val || val > SIZE_MAX || *s=='-') {
        fprintf(stderr,"invalid positive integer: %s\n",s); exit(2);
    }
    return (size_t)val;
}
static void barrier(void *p) {
    // Compiler barrier, not a hardware fence. Prevents dead-store elimination across passes.
    __asm__ __volatile__("" : : "r"(p) : "memory");
}
static size_t chase(const size_t *a,size_t start,size_t steps) {
    size_t i=start;
    for(size_t j=0;j<steps;j++) i=a[i];
    return i;
}
static size_t *make_ring(size_t bytes,size_t stride,uint64_t seed) {
    const size_t n=bytes/stride, gap=stride/sizeof(size_t);
    size_t *a=alloc64(bytes),*order=alloc64(n*sizeof(size_t));
    memset(a,0,bytes);
    for(size_t i=0;i<n;i++) order[i]=i*gap;
    for(size_t i=n-1;i>0;i--) {
        size_t j=(size_t)(rnd(&seed)%(i+1));
        size_t t=order[i]; order[i]=order[j]; order[j]=t;
    }
    for(size_t i=0;i<n;i++) a[order[i]]=order[(i+1)%n];
    free(order);
    return a;
}
static int verify_ring(const size_t *a,size_t bytes,size_t stride) {
    size_t n=bytes/stride,gap=stride/sizeof(size_t),i=0;
    unsigned char *seen=calloc(n,1);
    if(!seen) return 0;
    for(size_t k=0;k<n;k++) {
        if(i%gap || i/gap>=n || seen[i/gap]) { free(seen); return 0; }
        seen[i/gap]=1;
        i=a[i];
    }
    free(seen);
    return i==0;
}
__attribute__((noinline))
static void copy_pass(uint64_t *restrict dst,const uint64_t *restrict src,size_t words) {
    for(size_t i=0;i<words;i++) dst[i]=src[i];
    barrier(dst);
}
typedef struct {
    atomic_int start,stop;
    uint64_t *src,*dst;
    size_t bytes, passes;
    uint64_t elapsed,begin,end;
} Pressure;
static void *pressure_loop(void *arg) {
    Pressure *p=arg;
    while(!atomic_load_explicit(&p->start,memory_order_acquire)) {}
    uint64_t begin=now_ns(); p->begin=begin;
    do {
        copy_pass(p->dst,p->src,p->bytes/sizeof(uint64_t));
        p->passes++;
    } while(!atomic_load_explicit(&p->stop,memory_order_acquire));
    p->end=now_ns(); p->elapsed=p->end-begin;
    return NULL;
}
static void pressure_init(Pressure *p,size_t bytes) {
    p->bytes=bytes; p->passes=0; p->elapsed=0;
    atomic_init(&p->start,0); atomic_init(&p->stop,0);
    p->src=alloc64(bytes); p->dst=alloc64(bytes);
    for(size_t i=0;i<bytes/8;i++) p->src[i]=(uint64_t)i;
    memset(p->dst,0,bytes);
}
static void copy_bench(size_t bytes,size_t repeats,size_t target_mib) {
    uint64_t *src=alloc64(bytes),*dst=alloc64(bytes);
    size_t words=bytes/8, passes=(target_mib*1024*1024)/bytes;
    if(!passes) passes=1;
    for(size_t i=0;i<words;i++) src[i]=(uint64_t)i^UINT64_C(0x55aaaa);
    memset(dst,0,bytes);
    copy_pass(dst,src,words);
    for(size_t r=0;r<repeats;r++) {
        uint64_t t=now_ns();
        for(size_t k=0;k<passes;k++) copy_pass(dst,src,words);
        uint64_t elapsed=now_ns()-t;
        if(memcmp(src,dst,bytes)) { fprintf(stderr,"copy incorrect\n"); exit(1); }
        uint64_t logical=(uint64_t)passes*bytes*2;
        printf("copy,%zu,8,0,%zu,%zu,%" PRIu64 ",%" PRIu64 ",%.6f,0\n",bytes,r+1,passes,elapsed,logical,(double)logical/elapsed);
        sink ^= dst[words/2];
    }
    free(src); free(dst);
}
static void latency_bench(size_t bytes,size_t stride,size_t repeats,size_t steps,size_t pressure_mib) {
    size_t *a=make_ring(bytes,stride,UINT64_C(0xf357c913ac));
    size_t n=bytes/stride;
    if(!verify_ring(a,bytes,stride)) { fprintf(stderr,"invalid ring\n"); exit(1); }
    size_t loop=steps<n?n:steps;
    for(size_t r=0;r<repeats;r++) {
        size_t pos=chase(a,0,n); // touch every link once before timed traversal
        Pressure p; pthread_t th;
        if(pressure_mib) {
            pressure_init(&p,pressure_mib*1024*1024);
            if(pthread_create(&th,NULL,pressure_loop,&p)) { fprintf(stderr,"pthread_create failed\n"); exit(1); }
            atomic_store_explicit(&p.start,1,memory_order_release);
            struct timespec settle={0,2000000L};
            nanosleep(&settle,NULL);
        }
        uint64_t t=now_ns();
        pos=chase(a,pos,loop);
        uint64_t elapsed=now_ns()-t;
        double bg=0.0;
        if(pressure_mib) {
            atomic_store_explicit(&p.stop,1,memory_order_release); pthread_join(th,NULL);
            if(p.begin>t || p.end<t+elapsed) { fprintf(stderr,"worker timing did not bracket measurement\n"); exit(1); }
            bg=(double)p.passes*p.bytes*2/p.elapsed;
            if(memcmp(p.src,p.dst,p.bytes)) { fprintf(stderr,"pressure copy incorrect\n"); exit(1); }
            free(p.src); free(p.dst);
        }
        // Compute expected position outside timed region with a shorter equivalent walk.
        if(pos!=chase(a,0,loop%n)) { fprintf(stderr,"chase incorrect\n"); exit(1); }
        sink ^= pos;
        printf("latency,%zu,%zu,%zu,%zu,%zu,%" PRIu64 ",0,%.6f,%.6f\n",bytes,stride,pressure_mib,r+1,loop,elapsed,(double)elapsed/loop,bg);
    }
    free(a);
}
int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"selftest")) {
        size_t *a=make_ring(8192,64,123);
        if(!verify_ring(a,8192,64) || chase(a,0,128)!=0) return 1;
        a[0]=0;
        if(verify_ring(a,8192,64)) return 1; // deliberate failure must be detected
        free(a);
        uint64_t x[7]={1,2,3,4,5,6,7}, y[7]={0};
        copy_pass(y,x,7); if(memcmp(x,y,sizeof x)) return 1;
        puts("PASS: ring permutation, wraparound, corrupted ring rejection, copy"); return 0;
    }
    if(argc<5 || argc>7) {
        fprintf(stderr,"usage: %s latency SIZE_KIB REPEATS STEPS [STRIDE_BYTES] [PRESSURE_MIB]\n       %s copy SIZE_KIB REPEATS TARGET_MIB\n",argv[0],argv[0]); return 2;
    }
    size_t kib=argnum(argv[2]),repeat=argnum(argv[3]),work=argnum(argv[4]);
    // Conservative bounds to avoid accidental runaway allocation or execution.
    if(kib>262144 || repeat>30 || work>1000000000) return 2;
    size_t bytes=kib*1024;
    puts("mode,size_bytes,stride_bytes,pressure_mib,repeat,operations,elapsed_ns,logical_bytes,value,background_GBps");
    if(!strcmp(argv[1],"latency")) {
        size_t stride=argc>5?argnum(argv[5]):64, pressure=argc>6?argnum(argv[6]):0;
        if(stride<sizeof(size_t)||stride%sizeof(size_t)||bytes%stride||stride>bytes/2||pressure>128) return 2;
        latency_bench(bytes,stride,repeat,work,pressure);
    } else if(!strcmp(argv[1],"copy") && argc==5 && work<=4096) copy_bench(bytes,repeat,work);
    else return 2;
    return 0;
}
