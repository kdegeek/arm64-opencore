# arcturus-engine: the Metal driver's core, and its tests.
#
#   make test            build and run the tests on this machine (macOS or Linux, any C++17 compiler), against the
#                        fake GPU (include/arcturus-engine/fake_gpu.hpp), which runs the command streams it is given
#   make test-poison     the same with every byte handed out unzeroed filled with garbage first
#   make tsan            the same under ThreadSanitizer (out/host-thread/)
#   make asan            the same under AddressSanitizer (out/host-address/)
#   make check           the tests, then the Metal plug-in (plugin/) on this Mac twice: as hakios-xnu-kernel builds it without
#                        arcturus-engine, and with it (plugin/tests/arcturus-plugin-test.sh; macOS only)
#   make ios             the library and the probe for iOS 16.5 on the phone (needs the iPhoneOS 16.5 SDK; THEOS
#                        or SDK= says where), into out/ios/ (make darwin: the same)
#   make chips           the Adreno chips of the table and what the engine does with each
#   make bench-encode    CPU time of recording a draw, on this machine
#   make clean

CXX       ?= c++
CXXFLAGS  ?= -O2 -g
# `override`: a CXXFLAGS given on the command line replaces the variable, and the flags below used to go with it
# (make test CXXFLAGS=-O1 then found no headers)
override CXXFLAGS += -std=c++17 -Wall -Wextra -Werror -Iinclude
SAN       ?=
ifneq ($(SAN),)
override CXXFLAGS += -fsanitize=$(SAN) -fno-omit-frame-pointer
endif
HOSTOUT   = out/host$(if $(SAN),-$(SAN))
.DEFAULT_GOAL := test

# The host tools that make shader kernels into fixtures (tools/kernels.mk), and the link of Mesa's compiler libraries
# (tools/compiler.mk). `make test MESA=1` puts the compiler into the test binary (against MESA_SRC/MESA_BUILD, a Mesa
# host build with darwin's AIR front end in it) and compiler_test compares it with the fixture; without MESA=1 the
# tests build on any C++17 and compileAir() is a refusal by name. Included here, before the rules, so that HOSTOUT and
# the flags are settled when the rules are read.
# the darwin tree (DARWIN=) and what its builds put beside it (XNUDEPS=: the cross compiler, the Mesa builds), named
# before the fragments: compiler.mk reads the iOS Mesa build's -D set from $(XNUDEPS)/build/mesa at parse time, which
# an unset one would turn into a silent empty set. As components/metal/plugin/ of a tree with kernel/env.sh, that tree, and XNUDEPS as
# that file sets it (export it, or source kernel/env.sh first); as arcturus-engine/ of the older tree, that tree and its
# xnu-deps/; beside it, DARWIN= or the workspace of old
DARWIN    ?= $(if $(wildcard ../../kernel/env.sh),../..,$(if $(wildcard ../kernel/env.sh),..,$(if $(wildcard ../../../kernel/env.sh),../../..,$(if $(wildcard ../xnu/apply.sh),..,../workspace))))
XNUDEPS   ?= $(abspath $(DARWIN))/xnu-deps
# arm64 for iOS 16.5; arm64e for iOS 26 and 27, whose processes load no other (darwin/userland/arcturus.sh)
IOS_ARCH  ?= arm64
-include tools/kernels.mk
-include tools/compiler.mk
ifneq ($(strip $(MESA)),)
override CXXFLAGS += -DARCTURUS_ENGINE_MESA $(ARCTURUS_ENGINE_MESA_CXXFLAGS)
HOSTLIBS  += $(ARCTURUS_ENGINE_MESA_LIBS)
HOSTOUT   = out/host-mesa$(if $(SAN),-$(SAN))
endif
# the SDK: DARWIN_SDK (as kernel/build.sh takes it), or as darwin lays it out: theos, or on macOS xnu-deps/theos-mac
SDK       ?= $(abspath $(firstword $(wildcard $(DARWIN_SDK) $(THEOS)/sdks/iPhoneOS16.5.sdk $(DARWIN)/xnu-deps/theos-mac/sdks/iPhoneOS16.5.sdk $(HOME)/theos/sdks/iPhoneOS16.5.sdk)))
ifeq ($(shell uname),Darwin)
IOS_CXX   ?= xcrun clang++ -arch arm64 -isysroot $(SDK) -miphoneos-version-min=16.0
IOS_AR    ?= ar rcs
# (render_test's darwin_bench_mark is a weak import a sampler may give: Apple's linker wants it named as left undefined,
# where Linux's takes a weak symbol that is not there as it is)
HOSTLIBS  += -Wl,-U,_darwin_bench_mark
else
# On Linux the cross compiler is darwin's wrapper around clang and the cctools linker (xnu-deps/host/bin, laid out by
# xnu-deps/setup.sh), and the archive must be in the form Apple's ld reads: with GNU ar's symbol table the probe failed
# to link against every symbol of the library.
IOS_CXX   ?= $(XNUDEPS)/host/bin/xnu-clang++ -arch $(IOS_ARCH) -isysroot $(SDK) -miphoneos-version-min=16.0
IOS_AR    ?= llvm-ar --format=darwin rcs
endif

CORE      = src/pm4.cpp src/gpu.cpp src/command.cpp src/compute.cpp src/texture.cpp src/render.cpp src/link.cpp src/compiler.cpp src/metallib.cpp src/c_api.cpp
HOST      = $(CORE) src/fake_gpu.cpp
TESTS     = $(wildcard validation/*_test.cpp) validation/main.cpp

.PHONY: chips cache-key-check test test-poison tsan asan check ios darwin clean sweep helper helper-test bench-encode

# (and the front end's archive: a test binary linked before the front end changed passed or failed for the old one)
$(HOSTOUT)/tests: $(HOST) $(TESTS) $(wildcard include/arcturus-engine/*.hpp) $(wildcard validation/fixtures/*.hpp) validation/test.hpp runtime/ca_paths.c runtime/ca_paths.h \
		$(if $(strip $(MESA)),$(MESA_BUILD)/src/compiler/air/libair.a)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -pthread -o $@ $(HOST) $(TESTS) $(HOSTLIBS)

# every Adreno the table has a row for, and what the engine does with it (tools/chips.cpp): where help is wanted
$(HOSTOUT)/chips: tools/chips.cpp $(wildcard include/arcturus-engine/*.hpp)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -o $@ tools/chips.cpp
chips: $(HOSTOUT)/chips
	@$(HOSTOUT)/chips

# what recording a draw costs the CPU (tools/encode-bench.cpp), on this machine, for comparing builds
$(HOSTOUT)/encode-bench: tools/encode-bench.cpp $(HOST) $(wildcard include/arcturus-engine/*.hpp)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -pthread -o $@ tools/encode-bench.cpp $(HOST) $(HOSTLIBS)
bench-encode: $(HOSTOUT)/encode-bench
	$(HOSTOUT)/encode-bench

# the metallib sweep (tools/sweep.cpp): every function of the libraries given through the compiler, the refusals counted;
# `make sweep MESA=1` builds $(HOSTOUT)/sweep, then run it on the libraries where they lie (relinked when the front end's
# archive changes, as the tests are: a sweep of the old front end reports refusals the new one does not make)
$(HOSTOUT)/sweep: tools/sweep.cpp $(HOST) $(wildcard include/arcturus-engine/*.hpp) \
		$(if $(strip $(MESA)),$(MESA_BUILD)/src/compiler/air/libair.a)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -pthread -o $@ tools/sweep.cpp $(HOST) $(HOSTLIBS)

sweep: $(HOSTOUT)/sweep

# (with the compiler in, compiler_test compiles every tools/kernels/*.ll against its fixture: their bitcode must be there)
test: $(HOSTOUT)/tests $(if $(strip $(MESA)),$(KERNEL_BC))
	$(HOSTOUT)/tests

# the same tests with the memory the driver hands out unzeroed full of garbage, as a recycled buffer can be
test-poison: $(HOSTOUT)/tests $(if $(strip $(MESA)),$(KERNEL_BC))
	ARCTURUS_ENGINE_POISON=1 $(HOSTOUT)/tests

tsan:
	$(MAKE) test SAN=thread

asan:
	$(MAKE) test SAN=address

# (a list, not "every header but some": a header the compiler does not include -- the chip profiles' chip*.hpp and a7xx.hpp,
# the registers of another generation -- emptied the seed of compiled stages in the root image the same way when it was
# added: g++ -MM src/compiler.cpp names exactly these, in this order)
IOS_CACHE_HEADERS := $(addprefix include/arcturus-engine/,a6xx.hpp compiler.hpp compute.hpp kernel.hpp render.hpp texture.hpp)

# the compiled-stage cache's key (IOS_CACHE_HEADERS) names every driver header src/compiler.cpp includes that is not one
# of the command buffers', the device's and the library reader's (see there), and none that it does not
cache-key-check:
	@have="$$($(CXX) -std=c++17 -Iinclude -MM -MG src/compiler.cpp | tr ' ' '\n' | grep 'include/arcturus-engine/.*hpp' | grep -v '/command.hpp\|/gpu.hpp\|/pm4.hpp\|/fake_gpu.hpp\|/metallib.hpp' | sort | tr '\n' ' ')"; \
	want="$$(echo $(IOS_CACHE_HEADERS) | tr ' ' '\n' | sort | tr '\n' ' ')"; \
	if [ "$$have" != "$$want" ]; then echo "IOS_CACHE_HEADERS is out of date: compiler.cpp includes $$have, the key has $$want"; exit 1; fi; echo "cache key: ok"

check: cache-key-check test test-poison
	runtime/validation/arcturus-plugin-test.sh
	GPU=1 runtime/validation/arcturus-plugin-test.sh

# (the probe compiles in the fixtures as they are in the repository; a host build of Mesa is needed only to make them again)
ios: out/ios/libarcturus-engine.a out/ios/arcturus-engine-probe

darwin: ios

# with MESA=1 the compiler goes to the phone too, against the iOS build of Mesa's libraries (IOS_MESA_BUILD, tools/compiler.mk)
IOS_CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Werror
IOS_LIBS     =
ifneq ($(strip $(MESA)),)
IOS_CXXFLAGS += -DARCTURUS_ENGINE_MESA $(ARCTURUS_ENGINE_IOS_MESA_CXXFLAGS)
IOS_LIBS     += $(ARCTURUS_ENGINE_IOS_MESA_LIBS)
# the compiled-stage cache's key (src/compiler.cpp: kCacheBuild): what the compiler is made of -- its source, the
# driver's headers and the Mesa archives linked in -- and not when it was built, so that a cache kept on the phone
# across boots (var_store) outlives a rebuild of the plug-in that changed nothing of the compiler
# (not the headers the compiler does not use: command.hpp, gpu.hpp, pm4.hpp, fake_gpu.hpp and metallib.hpp are the
# command buffers', the device's and the library reader's, and an edit of a pass's bookkeeping in command.hpp emptied
# the window server's cache as a compiler change would: 361 stages compiled again on the next boot)
IOS_CACHE_BUILD := $(shell cat src/compiler.cpp $(IOS_CACHE_HEADERS) $(wildcard $(filter %.a,$(ARCTURUS_ENGINE_IOS_MESA_LIBS))) 2>/dev/null \
	| (sha256sum 2>/dev/null || shasum -a 256) | cut -c1-24)
ifneq ($(strip $(IOS_CACHE_BUILD)),)
IOS_CXXFLAGS += -DARCTURUS_ENGINE_CACHE_BUILD='"$(IOS_CACHE_BUILD)"'
endif
endif

out/ios/libarcturus-engine.a: $(CORE) src/fake_gpu.cpp src/iokit_transport.cpp $(wildcard include/arcturus-engine/*.hpp)
	@mkdir -p out/ios/obj
	cd out/ios/obj && for f in $(CORE) src/fake_gpu.cpp src/iokit_transport.cpp; do \
		$(IOS_CXX) $(IOS_CXXFLAGS) -I../../../include -c ../../../$$f || exit 1; done
	rm -f $@ && $(IOS_AR) $@ out/ios/obj/*.o

# (and the front end's archive, as the host tests: a probe linked before the front end changed tests the old one)
out/ios/arcturus-engine-probe: tools/probe.cpp out/ios/libarcturus-engine.a $(wildcard validation/fixtures/*.hpp) \
		$(if $(strip $(MESA)),$(IOS_MESA_BUILD)/src/compiler/air/libair.a)
	$(IOS_CXX) $(IOS_CXXFLAGS) -Iinclude -o $@ tools/probe.cpp out/ios/libarcturus-engine.a $(IOS_LIBS) \
		-framework IOKit -framework CoreFoundation -framework IOSurface

# render_test on the phone, the fake GPU as on the host: the same encoding timed on both processors
# (ARCTURUS_ENGINE_BENCH=N out/ios/arcturus-engine-tests the_cost_of_a_draw; darwin_bench_mark, the bracket a sampler may give
# the timed loop, left undefined: a weak import)
out/ios/arcturus-engine-tests: validation/main.cpp validation/render_test.cpp validation/test.hpp out/ios/libarcturus-engine.a $(wildcard validation/fixtures/*.hpp)
	$(IOS_CXX) $(IOS_CXXFLAGS) -Iinclude -Ivalidation -o $@ validation/main.cpp validation/render_test.cpp out/ios/libarcturus-engine.a $(IOS_LIBS) \
		-framework IOKit -framework CoreFoundation -framework IOSurface -Wl,-U,_darwin_bench_mark

# a kernel's bitcode as a header, for a probe that compiles it on the phone (our own kernels only: tools/kernels/*.ll)
validation/fixtures/%_bc.hpp: out/host/kernels/%.bc tools/bc-header.py
	python3 -I tools/bc-header.py $< $* > $@

CARGO     ?= $(or $(shell command -v cargo 2>/dev/null),$(firstword $(wildcard $(HOME)/.rustup/toolchains/*/bin/cargo)))
RUSTC     ?= $(or $(shell command -v rustc 2>/dev/null),$(patsubst %/cargo,%/rustc,$(CARGO)))

helper:
	@test -n "$(CARGO)" || { echo "arcturus: cargo not found on PATH or ~/.rustup" >&2; exit 1; }
	PATH="$(dir $(CARGO)):$(PATH)" RUSTC="$(RUSTC)" $(CARGO) build --manifest-path helper/Cargo.toml --release

helper-test:
	@test -n "$(CARGO)" || { echo "arcturus: cargo not found on PATH or ~/.rustup" >&2; exit 1; }
	PATH="$(dir $(CARGO)):$(PATH)" RUSTC="$(RUSTC)" $(CARGO) test --manifest-path helper/Cargo.toml

clean:
	rm -rf out helper/target
