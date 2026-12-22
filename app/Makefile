.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM がありません。devkitPro の msys2 のシェルから実行してください")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

-include $(TOPDIR)/local.mk

VERSION     := 0.0.0
CATALOG_URL ?= https://github.com/Yota1430/3gxStore/releases/download/catalog/catalog.json
APP_URL     ?= https://github.com/Yota1430/3gxStore/releases/download/catalog/app.json
API_URL     ?= https://api.github.com

ifeq ($(TEST),1)
TARGET      := 3gxStore-test
BUILD       := build-test
APP_TITLE   := 3gx Store (Test)
DEFINES     := -DSTORE_TEST
else
TARGET      := 3gxStore
BUILD       := build
APP_TITLE   := 3gx Store
DEFINES     :=
endif
APP_DESCRIPTION := Find and install 3gx plugins
APP_AUTHOR  := 3gxStore
SOURCES     := source source/core source/platform source/ui
DEFINES     += -DSTORE_VERSION='"$(VERSION)"' -DCATALOG_URL='"$(CATALOG_URL)"' -DAPP_URL='"$(APP_URL)"' -DAPI_URL='"$(API_URL)"'
ifneq ($(strip $(REQUEST_URL)),)
DEFINES     += -DREQUEST_URL='"$(strip $(REQUEST_URL))"'
endif
SETTINGS    := $(CATALOG_URL) $(APP_URL) $(VERSION) $(API_URL) $(strip $(REQUEST_URL))

ARCH     := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS   := -g -O2 -Wall -Wextra -Wshadow -mword-relocations -ffunction-sections -fdata-sections $(ARCH) $(INCLUDE) -D__3DS__ $(DEFINES)
CXXFLAGS := $(CFLAGS) -std=gnu++17 -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -Wl,-Map,$(notdir $*.map)
LIBS     := -lcitro2d -lcitro3d -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm
LIBDIRS  := $(PORTLIBS) $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)
export LD       := $(CXX)
export OFILES   := $(foreach dir,$(SOURCES),$(patsubst %.cpp,%.o,$(notdir $(wildcard $(dir)/*.cpp))))
export INCLUDE  := -I$(CURDIR)/source $(foreach dir,$(LIBDIRS),-isystem $(dir)/include)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export APP_ICON := $(TOPDIR)/icon.png
export _3DSXFLAGS += --smdh=$(OUTPUT).smdh

.PHONY: all cia clean

all:
	@mkdir -p $(BUILD)
	@printf '%s\n' '$(SETTINGS)' | cmp -s - $(BUILD)/settings.txt || printf '%s\n' '$(SETTINGS)' > $(BUILD)/settings.txt
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

BANNERTOOL ?= bannertool
VERSION_NUMBERS := $(subst ., ,$(VERSION))
cia: all
	@$(BANNERTOOL) makebanner -ci cia/banner.cgfx -a cia/banner.wav -o $(BUILD)/banner.bnr
	@makerom -f cia -o $(TARGET).cia -elf $(TARGET).elf -rsf cia/app.rsf -icon $(TARGET).smdh -banner $(BUILD)/banner.bnr \
		-target t -exefslogo -major $(word 1,$(VERSION_NUMBERS)) -minor $(word 2,$(VERSION_NUMBERS)) -micro $(word 3,$(VERSION_NUMBERS))
	@echo built ... $(TARGET).cia

clean:
	@rm -rf build build-test $(foreach t,3gxStore 3gxStore-test,$(t).3dsx $(t).cia $(t).smdh $(t).elf)

else

$(OUTPUT).3dsx: $(OUTPUT).elf $(OUTPUT).smdh
$(OUTPUT).elf: $(OFILES)
App.o AppDraw.o AppMore.o AppUpdate.o Network.o: settings.txt

-include $(DEPSDIR)/*.d

endif
