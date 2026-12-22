/* Host test of the RISC OS MWC code in ysthreadpool.cpp (ysce_public 13).
   Run with one mode:
     mwc        MWC loaded (3 workers): the pool's threads ask for a worker,
                are named, and the program default is off again afterwards;
     nomwc      MWC not loaded: threads made as before, no names;
     off        YSFlight$MWC=0: MWC never asked for;
     threadsoff YSFlight$Threads=0: no threads, tasks run in order;
     nest       scopes nest: the inner one ending doesn't stop the outer. */
#define _GNU_SOURCE 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <atomic>
#include <string>
#include <vector>
#include <mutex>
#include "ysthreadpool.h"

static int fails=0,checks=0;
#define CHECK(c) do{ ++checks; if(!(c)){ ++fails; printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c); } }while(0)

// ---- fake UnixLib ----
static bool mwcLoaded=false;
static int programDefault=0,defaultCalls1=0;
static std::mutex lk;
static std::vector <int> createdWithDefault;   // the default at each pthread_create
static std::vector <std::string> names;

extern "C" int pthread_mwc_default_np(int on)
{
	if(on!=0 && on!=1) return 22;
	programDefault=on;
	if(on) ++defaultCalls1;
	return 0;
}
extern "C" long sysconf(int name)
{
	if(_SC_NPROCESSORS_ONLN==name)
	{
		return (mwcLoaded && programDefault) ? 4 : 1;
	}
	static long (*real)(int)=(long (*)(int))dlsym(RTLD_NEXT,"sysconf");
	return real(name);
}
typedef int (*create_fn)(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
extern "C" int pthread_create(pthread_t *t,const pthread_attr_t *a,void *(*fn)(void *),void *arg)
{
	static create_fn real=(create_fn)dlsym(RTLD_NEXT,"pthread_create");
	{ std::lock_guard <std::mutex> g(lk); createdWithDefault.push_back(programDefault); }
	return real(t,a,fn,arg);
}
extern "C" int pthread_setname_np(pthread_t,const char *name)
{
	std::lock_guard <std::mutex> g(lk);
	names.push_back(name);
	return 0;
}

static void RunTasks(YsThreadPool &pool)
{
	std::atomic <int> sum(0);
	std::vector <std::function <void()> > task;
	for(int i=1; i<=10; ++i) task.push_back([&sum,i]{ sum+=i; });
	pool.Run(task.size(),task.data());
	CHECK(55==sum);
}

int main(int ac,char *av[])
{
	std::string mode=(1<ac ? av[1] : "mwc");
	unsetenv("YSFlight$MWC"); unsetenv("YSFlight$Threads");
	if("mwc"==mode || "nest"==mode) mwcLoaded=true;
	if("off"==mode) { mwcLoaded=true; setenv("YSFlight$MWC","0",1); }
	if("threadsoff"==mode) { mwcLoaded=true; setenv("YSFlight$Threads","0",1); }

	if("nest"==mode)
	{
		{
			YsRiscOsMwcScope outer;
			CHECK(outer.On() && 1==programDefault);
			{
				YsRiscOsMwcScope inner;
				CHECK(1==programDefault);
			}
			CHECK(1==programDefault);   // still the outer's
		}
		CHECK(0==programDefault);
		printf("host-mwc %s: %d checks, %d failed\n",mode.c_str(),checks,fails);
		return fails ? 1 : 0;
	}

	{
		YsThreadPool pool(4);
		CHECK(0==programDefault);           // never left on for other threads
		if("mwc"==mode)
		{
			CHECK(4==YsRiscOsMwcCores());
			CHECK(4==pool.size());
			CHECK(4==(int)createdWithDefault.size());
			for(auto d : createdWithDefault) CHECK(1==d);
			CHECK(4==(int)names.size());
			CHECK(4==names.size() && "YSFlight pool 1"==names[0] && "YSFlight pool 4"==names[3]);
			for(auto &n : names) CHECK(n.size()<=15);
		}
		else if("nomwc"==mode)
		{
			CHECK(0==YsRiscOsMwcCores());
			CHECK(4==(int)createdWithDefault.size());
			for(auto d : createdWithDefault) CHECK(0==d);
			CHECK(names.empty());
		}
		else if("off"==mode)
		{
			CHECK(0==YsRiscOsMwcCores());
			CHECK(0==defaultCalls1);          // MWC never asked for
			for(auto d : createdWithDefault) CHECK(0==d);
			CHECK(names.empty());
		}
		else if("threadsoff"==mode)
		{
			CHECK(0==YsRiscOsMwcCores());
			CHECK(0==pool.size());
			CHECK(createdWithDefault.empty());
			CHECK(0==defaultCalls1);
		}
		RunTasks(pool);
		RunTasks(pool);
		// A thread made later, outside a scope (a network thread, say): core 0.
		size_t n=createdWithDefault.size();
		std::thread t([]{});
		t.join();
		CHECK(createdWithDefault.size()==n+1 && 0==createdWithDefault.back());
	}
	printf("host-mwc %s: %d checks, %d failed\n",mode.c_str(),checks,fails);
	return fails ? 1 : 0;
}
