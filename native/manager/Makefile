# Run via tools/build-manager.sh from the checkout root.
out := build/manager
NBT_SDK_DIR := $(out)/sdk
all: $(out)/suprapro.so
include $(NBT_SDK_DIR)/nbt-sdk.mk

inc := -I$(out) -Inative/sport -Inative/supralink -Iassets/generated
flags := -std=c++11 -Wall -Wextra -Werror -O2 $(inc)
obj := $(out)/main.o
-include $(out)/main.d
$(obj): native/manager/main.cpp $(out)/glyphs.inc | nbt-sdk-mod
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(flags) -MMD -c $< -o $@
$(out)/suprapro.so: $(obj) $(NBT_SDK_MOD_DEPS)
	$(call nbt_module_link,$@,$(obj),MIT)

.PHONY: live
live: $(out)/suprapro-live
	@$(NBT_LLVM_BIN)/llvm-nm -D --defined-only $< | grep -qw kdMain
-include $(out)/live.d
$(out)/most_proto.o: native/src/most/most_proto.c native/src/most/most_proto.h | nbt-sdk-qnx
	$(NBT_QNX_CC) $(NBT_QNX_CFLAGS) -O2 -c $< -o $@
$(out)/live.o: native/manager/main.cpp native/manager/Makefile $(out)/glyphs.inc | nbt-sdk-qnx
	$(NBT_QNX_CXX) $(NBT_QNX_CXXFLAGS) $(NBT_QNX_SDK_INC) $(flags) -DSUPRAPRO_LIVE -DSUPRAPRO_MOST -MMD -c $< -o $@
$(out)/suprapro-live: $(out)/live.o $(out)/most_proto.o $(NBT_SDK_UI_QNX_LIBS)
	$(call nbt_qnx_link,$@,$^,$(NBT_SDK_QNX_LDLIBS))
