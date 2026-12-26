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
