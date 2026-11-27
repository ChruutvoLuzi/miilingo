#---------------------------------------------------------------------------------
# Miilingo - based on the devkitPro 3DS application template
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing header files
# ROMFS is the folder packed into the app as its read-only file system
# APP_TITLE, APP_DESCRIPTION and APP_AUTHOR go into the SMDH file
# ICON is the 48x48 icon (.png), relative to the project folder
#
# For the installable .cia ("make cia"):
# RSF describes the title to makerom
# BANNER_IMAGE (256x128 .png) and BANNER_AUDIO (.wav, up to 3 seconds) make the
#   banner the HOME Menu shows on the top screen
# UNIQUE_ID is the title's number on the console; changing it makes a new title
# VERSION_* is the title version a console compares when it installs an update
#---------------------------------------------------------------------------------
TARGET		:=	Miilingo
BUILD		:=	build
SOURCES		:=	source
INCLUDES	:=	source
ROMFS		:=	romfs

APP_TITLE	:=	Miilingo
APP_DESCRIPTION	:=	Language lessons for your 3DS
APP_AUTHOR	:=	ChruutvoLuzi
ICON		:=	icon.png

RSF		:=	assets/cia/app.rsf
BANNER_IMAGE	:=	assets/cia/banner.png
BANNER_AUDIO	:=	assets/cia/banner.wav
PRODUCT_CODE	:=	CTR-H-MIIL
UNIQUE_ID	:=	0xF3D11
VERSION_MAJOR	:=	1
VERSION_MINOR	:=	0
VERSION_MICRO	:=	0

# makerom and bannertool are not part of devkitPro. They are found on the PATH
# or in tools/bin.
export PATH	:=	$(TOPDIR)/tools/bin:$(PATH)

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -Wextra -O2 -mword-relocations \
			-ffunction-sections \
			$(ARCH)

# opusfile.h includes the opus headers without their folder name
CFLAGS	+=	$(INCLUDE) -I$(PORTLIBS)/include/opus -D__3DS__ -std=gnu11

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS	:= -lcitro2d -lcitro3d -lopusfile -lopus -logg -lpng -lz -lctru -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(PORTLIBS) $(CTRULIB)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))

export LD	:=	$(CC)

export OFILES_SOURCES 	:=	$(CFILES:.c=.o)
export OFILES := $(OFILES_SOURCES)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export _3DSXDEPS	:=	$(if $(NO_SMDH),,$(OUTPUT).smdh)

export APP_ICON := $(TOPDIR)/$(ICON)

ifeq ($(strip $(NO_SMDH)),)
	export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh
endif

export _3DSXFLAGS += --romfs=$(CURDIR)/$(ROMFS)

.PHONY: all cia clean

#---------------------------------------------------------------------------------
all: $(BUILD) $(ROMFS)/font.bcfnt $(ROMFS)/chalk.bcfnt
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

# The same build, then packed as a title for the HOME Menu
cia: $(BUILD) $(ROMFS)/font.bcfnt $(ROMFS)/chalk.bcfnt
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile $(OUTPUT).cia

$(BUILD):
	@mkdir -p $@

# The app's font: Nunito SemiBold, only the letters listed in glyphs.txt
$(ROMFS)/font.bcfnt: assets/font/Nunito-SemiBold.ttf assets/font/glyphs.txt
	@echo font.bcfnt
	@mkbcfnt -s 20 -w assets/font/glyphs.txt -o $@ assets/font/Nunito-SemiBold.ttf

# The handwriting on the blackboard: Caveat Brush, the same letters
$(ROMFS)/chalk.bcfnt: assets/font/CaveatBrush-Regular.ttf assets/font/glyphs.txt
	@echo chalk.bcfnt
	@mkbcfnt -s 28 -w assets/font/glyphs.txt -o $@ assets/font/CaveatBrush-Regular.ttf

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf $(TARGET).cia

#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
# Not exported: as an environment variable the list grows past 64 KB with
# about 950 files, and msys2 then fails to start 3dsxtool.
ROMFS_FILES := $(shell find $(TOPDIR)/$(ROMFS) -type f)

$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS) $(ROMFS_FILES)

$(OUTPUT).elf	:	$(OFILES)

# makerom runs in the project folder so that every path it gets is a relative one
$(OUTPUT).cia	:	$(OUTPUT).elf $(OUTPUT).smdh banner.bnr $(TOPDIR)/$(RSF) $(ROMFS_FILES)
	@cd $(TOPDIR) && makerom -f cia -o $(TARGET).cia -target t -exefslogo \
		-elf $(TARGET).elf -rsf $(RSF) \
		-icon $(TARGET).smdh -banner $(BUILD)/banner.bnr \
		-major $(VERSION_MAJOR) -minor $(VERSION_MINOR) -micro $(VERSION_MICRO) \
		-DAPP_TITLE="$(APP_TITLE)" -DAPP_PRODUCT_CODE="$(PRODUCT_CODE)" \
		-DAPP_UNIQUE_ID=$(UNIQUE_ID) -DAPP_ROMFS="$(ROMFS)"
	@echo built ... $(notdir $@)

banner.bnr	:	$(TOPDIR)/$(BANNER_IMAGE) $(TOPDIR)/$(BANNER_AUDIO)
	@cd $(TOPDIR) && bannertool makebanner -i $(BANNER_IMAGE) -a $(BANNER_AUDIO) -o $(BUILD)/banner.bnr

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
