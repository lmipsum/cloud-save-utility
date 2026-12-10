#
# Playstation 3 Cloud Drive
# Copyright (C) 2013-2014 Mohammad Haseeb aka MHAQS
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <http://www.gnu.org/licenses/>.
#
#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(PSL1GHT)),)
$(error "Please set PSL1GHT in your environment. export PSL1GHT=<path>")
endif

include $(PSL1GHT)/ppu_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
#---------------------------------------------------------------------------------
TARGET		:=	cloud-save-utility
BUILD		:=	build
SOURCES		:=	source source/app source/auth source/console source/drive source/image source/json \
			source/launcher source/log source/net source/sync source/ui source/xmb shared
DATA		:=	data
INCLUDES	:=	source shared

# The import stubs of the system libraries PSL1GHT has none of: a folder each in stubs/, the
# library's name in lower case, built into a lib<folder>_stub.a the app links (stubs/common).
STUBS		:=	cellgame celluserinfo

SFOXML		:=	$(CURDIR)/sfo.xml
PKGFILES	:=	$(CURDIR)/package
ICON0		:=	$(CURDIR)/package/ICON0.PNG

TITLE		:=	Cloud Save Utility
APPID		:=	CSUT00001
CONTENTID	:=	CS0001-$(APPID)_00-0000000000000000

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------

CFLAGS		=	-O2 -Wall -mcpu=cell $(MACHDEP) $(INCLUDE) -DAPP_ID=\"$(APPID)\"
# make LOG_HOST=<PC address>: a debug build that sends its log there (see source/log/DebugLog.cpp).
ifneq ($(strip $(LOG_HOST)),)
CFLAGS		+=	-DLOG_HOST=\"$(LOG_HOST)\"
endif
CXXFLAGS	=	$(CFLAGS)

LDFLAGS		=	$(MACHDEP) -Wl,-Map,$(notdir $@).map

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(PORTLIBS)

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:=	-lcurl -lmbedtls -lmbedx509 -lmbedcrypto -ljson-c -lz \
			-lrsx -lgcm_sys -lsysutil -lsysfs -lssl -lnetctl -lnet -lsysmodule -lrt -llv2 -lm

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

export BUILDDIR	:=	$(CURDIR)/$(BUILD)

export STUBSDIR	:=	$(CURDIR)/stubs

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
sFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES	:=	$(addsuffix .o,$(BINFILES)) \
					$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) \
					$(sFILES:.s=.o) $(SFILES:.S=.o)

#---------------------------------------------------------------------------------
# build a list of include paths
#---------------------------------------------------------------------------------
export INCLUDE	:=	$(foreach dir,$(INCLUDES), -I$(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					$(LIBPSL1GHT_INC) \
					-I$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# build a list of library paths
#---------------------------------------------------------------------------------
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib) \
					$(LIBPSL1GHT_LIB)

export OUTPUT	:=	$(CURDIR)/$(TARGET)
.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).self

#---------------------------------------------------------------------------------
run:
	ps3load $(OUTPUT).self

#---------------------------------------------------------------------------------
pkg:	$(BUILD) $(OUTPUT).pkg
	
#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)
STUBLIBS	:=	$(foreach stub,$(STUBS),stubs/lib$(stub)_stub.a)
STUBOBJECTS	:=	$(foreach stub,$(STUBS),stubs/$(stub)/sprx.o)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf:	$(OFILES) $(STUBLIBS)

#---------------------------------------------------------------------------------
# A system library's import stub, as PSL1GHT builds its own (ppu/sprx/libsysutil/Makefile):
# libexport.c as 32-bit assembly, as the import header's pointers are 32 bits, and exports.S,
# joined into one object. The rules name their targets, or ppu_rules' %.a would be taken.
#---------------------------------------------------------------------------------
$(STUBLIBS):	stubs/lib%_stub.a:	stubs/%/sprx.o
	@rm -f $@
	@$(AR) rcs $@ $<

$(STUBOBJECTS):	stubs/%/sprx.o:	$(STUBSDIR)/common/libexport.c $(STUBSDIR)/common/exports.S \
		$(STUBSDIR)/%/config.h $(STUBSDIR)/%/exports.h
	@echo stub $*
	@mkdir -p $(@D)
	@$(CC) -S -m32 -iquote $(STUBSDIR)/$* $(STUBSDIR)/common/libexport.c -o $(@D)/libexport.s
	@$(CC) -c $(@D)/libexport.s -o $(@D)/libexport.o
	@$(CC) -x assembler-with-cpp $(MACHDEP) -mregnames -mcpu=cell -D__ASSEMBLY__ -Wa,-mcell \
		-iquote $(STUBSDIR)/$* -c $(STUBSDIR)/common/exports.S -o $(@D)/exports.o
	@$(PREFIX)ld -r $(@D)/exports.o $(@D)/libexport.o -o $@

#---------------------------------------------------------------------------------
# This rule links in binary data with the .bin extension
#---------------------------------------------------------------------------------
%.bin.o	:	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
