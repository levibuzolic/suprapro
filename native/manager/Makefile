# Run via tools/build-manager.sh from the checkout root.
out := build/manager
NBT_SDK_DIR := $(out)/sdk
all: $(out)/suprapro.so
include $(NBT_SDK_DIR)/nbt-sdk.mk

inc := -I$(out) -Inative/sport -Inative/telemetry -Iassets/generated
flags := -std=c++11 -Wall -Wextra -Werror -O2 $(inc)
obj := $(out)/demo-main.o
-include $(out)/demo-main.d
$(obj): native/manager/main.cpp $(out)/glyphs.inc | nbt-sdk-mod
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(flags) -MMD -MP -c $< -o $@
$(out)/suprapro.so: $(obj) $(NBT_SDK_MOD_DEPS)
	$(call nbt_module_link,$@,$(obj),MIT)

.PHONY: live
live: $(out)/suprapro-live
	@$(NBT_LLVM_BIN)/llvm-nm -D --defined-only $< | grep -qw kdMain
-include $(out)/live-main.d
$(out)/most_proto.o: native/telemetry/most_proto.c native/telemetry/most_proto.h | nbt-sdk-qnx
	$(NBT_QNX_CC) $(NBT_QNX_CFLAGS) -O2 -c $< -o $@
.PHONY: live-version
live-version:
	@printf '%s\n' '#define SUPRAPRO_BUILD "$(if $(SUPRAPRO_SEQUENCE),b$(SUPRAPRO_SEQUENCE),dev)"' > $(out)/live-version.tmp
	@cmp -s $(out)/live-version.tmp $(out)/live-version.h || cp $(out)/live-version.tmp $(out)/live-version.h
$(out)/live-main.o: live-version native/manager/main.cpp native/manager/Makefile $(out)/glyphs.inc | nbt-sdk-qnx
	$(NBT_QNX_CXX) $(NBT_QNX_CXXFLAGS) $(NBT_QNX_SDK_INC) $(flags) -DSUPRAPRO_LIVE -DSUPRAPRO_MOST -include $(out)/live-version.h -MMD -MP -c native/manager/main.cpp -o $@
$(out)/suprapro-live: $(out)/live-main.o $(out)/most_proto.o $(NBT_SDK_UI_QNX_LIBS)
	$(call nbt_qnx_link,$@,$^,$(NBT_SDK_QNX_LDLIBS))
