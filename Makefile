ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif

export WUT_ROOT  := $(DEVKITPRO)/wut
export WUPS_ROOT := $(DEVKITPRO)/wups
export WUMS_ROOT := $(DEVKITPRO)/wums

include $(WUPS_ROOT)/share/wups_rules

TARGET      := WiimoteToVPAD
BUILD       := build
SOURCES     := src
INCLUDES    := include

LIBDIRS     := $(WUPS_ROOT) $(WUMS_ROOT) $(WUT_ROOT)

export INCLUDE  := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                   -I$(CURDIR)/$(BUILD)

export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export CXXFLAGS := $(MACHDEP) -O2 -Wall -Wextra -std=c++20 $(INCLUDE)
export LDFLAGS  := $(MACHDEP) $(RPXSPECS) $(WUPSSPECS) -Wl,-Map,$(notdir $*.map)
export LIBS     := -lwups -lnotifications -lwut
export LD       := $(CXX)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
export OFILES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o)

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).wps $(TARGET).elf

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).wps: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
