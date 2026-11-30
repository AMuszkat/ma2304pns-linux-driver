# Makefile to build kernel in native linux machine or in raspberry pi 4 Merus audio codec/amplifier drivers
# "make crossall to crosscompile and build in a native linux host machine with the SD card connected"
# "make all to compile and build locally in a raspberry pi 4" 

KERNEL = 5.15.28-v7l+ #Replace kernel with you kernel source version keep "-v7l+" for Raspberry pi 4

REMOTE_RPI = pi@raspberrypi.local

REMOTE_PATH = /lib/modules/$(KERNEL)

LOCAL_BUILD = /home/$(USER)/linux

CODECS_KCONFIG = $(LOCAL_BUILD)/sound/soc/codecs/Kconfig
CODECS_MAKEFILE = $(LOCAL_BUILD)/sound/soc/codecs/Makefile

BCM_KCONFIG = $(LOCAL_BUILD)/sound/soc/bcm/Kconfig
BCM_MAKEFILE = $(LOCAL_BUILD)/sound/soc/bcm/Makefile

ROOT_SD = rootfs

crossall: clean pcodecs1 pcodecs2 pbcm1 pbcm2 poverlay crosscfg enablemodule crossmodules crossinstallmodules crossinstallbuild

all: clean cleanlocaldtbo pcodecs1 pcodecs2 pbcm1 pbcm2 poverlay cfg enablemodule modules installmodules installbuild

patch: pcodecs1 pcodecs2 pbcm1 pbcm2 poverlay enablemodule

pcodecs1 :
	cp linux/sound/soc/codecs/ma2304xx.*  $(LOCAL_BUILD)/sound/soc/codecs ;\
	sed -i '/endmenu/d' $(CODECS_KCONFIG) ;\
	echo "config SND_SOC_MA2304XX" >> $(CODECS_KCONFIG) ;\
	echo "	tristate \"Merus Audio Multilevel Class D amplifier\"" >> $(CODECS_KCONFIG) ;\
	echo "	depends on I2C" >> $(CODECS_KCONFIG) ;\
	echo "" >> $(CODECS_KCONFIG) ;\
	echo "endmenu" >> $(CODECS_KCONFIG)

pcodecs2 :
	echo "snd-soc-ma2304xx-objs := ma2304xx.o" >> $(CODECS_MAKEFILE) ;\
	echo "obj-\$$(CONFIG_SND_SOC_MA2304XX)	+= snd-soc-ma2304xx.o" >> $(CODECS_MAKEFILE)

pbcm1 :
	cp linux/sound/soc/bcm/*.c $(LOCAL_BUILD)/sound/soc/bcm ;\
	echo "" >> $(BCM_KCONFIG) ;\
	echo "config SND_BCM2708_SOC_MERUS_AMP_MAX" >> $(BCM_KCONFIG) ;\
	echo "	tristate \"Support for Merus Audio Multilevel Amp \"" >> $(BCM_KCONFIG) ;\
	echo "	depends on SND_BCM2708_SOC_I2S || SND_BCM2835_SOC_I2S" >> $(BCM_KCONFIG) ;\
	echo "	select SND_SOC_MA2304XX" >> $(BCM_KCONFIG) ;\
	echo "	help" >> $(BCM_KCONFIG) ;\
	echo "	  Say Y or M if you want to add support for Merus Amp Max." >> $(BCM_KCONFIG)

pbcm2 :
	echo "snd-soc-merus-amp-max-objs := merus-amp-max.o" >> $(BCM_MAKEFILE) ;\
	echo "obj-\$$(CONFIG_SND_BCM2708_SOC_MERUS_AMP_MAX) += snd-soc-merus-amp-max.o" >>  $(BCM_MAKEFILE)

poverlay :
	cp linux/arch/arm/boot/dts/overlays/*.dts $(LOCAL_BUILD)/arch/arm/boot/dts/overlays ;\
	sed -i '/justboom-digi.dtbo \\/ i\	merus-amp-max.dtbo \\' $(LOCAL_BUILD)/arch/arm/boot/dts/overlays/Makefile

crosscfg :
	cd /home/$(USER)/linux ;\
	KERNEL=kernel7l ;\
	make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- bcm2711_defconfig

enablemodule :
	sed -i  '/# CONFIG_SND_BCM2708_SOC_MERUS_AMP_MAX is not set/ c\CONFIG_SND_BCM2708_SOC_MERUS_AMP_MAX=m' $(LOCAL_BUILD)/.config ;\
	sed -i '/# CONFIG_SND_SOC_MA2304XX is not set/ c\CONFIG_SND_SOC_MA2304XX=m' $(LOCAL_BUILD)/.config

crossoverlay :
		cd /home/$(USER)/linux ;\
		time make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- dtbs -j 6

crossmodules :
	cd /home/$(USER)/linux ;\
	KERNEL=kernel7l ;\
	make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules dtbs zImage -j 12

crossimage :
	cd /home/$(USER)/linux ;\
	KERNEL=kernel7l ;\
	time make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- zImage -j 6

clean:
	sudo rm -f $(LOCAL_BUILD)/arch/arm/boot/dts/overlays/merus-amp-max.dtbo
	sudo rm -f $(LOCAL_BUILD)/sound/soc/codecs/.ma2304xx.*
	sudo rm -f $(LOCAL_BUILD)/sound/soc/codecs/snd-soc-ma2304xx.*
	sudo rm -f $(LOCAL_BUILD)/sound/soc/codecs/.snd-soc-ma2304xx.*
	sudo rm -f $(LOCAL_BUILD)/sound/soc/bcm/.merus-amp-max.*
	sudo rm -f $(LOCAL_BUILD)/sound/soc/bcm/snd-soc-merus-amp-max.*
	sudo rm -f $(LOCAL_BUILD)/sound/soc/bcm/.snd-soc-merus-amp-max.*

clean_pi:
	sudo ssh -o StrictHostKeyChecking=no $(REMOTE_RPI) rm -f $(REMOTE_PATH)/kernel/sound/soc/codecs/snd-soc-ma2304xx.ko ;\
	sudo ssh -o StrictHostKeyChecking=no $(REMOTE_RPI) rm -f $(REMOTE_PATH)/kernel/sound/soc/bcm/snd-soc-merus-amp-max.ko ;\
	sudo ssh -o StrictHostKeyChecking=no $(REMOTE_RPI) rm -f /boot/overlays/merus-amp-max.dtbo


#sudo ssh -o StrictHostKeyChecking=no $(REMOTE_RPI) rm -f $(REMOTE_PATH)/kernel/sound/soc/codecs/snd-soc-ma2304xx.ko $(REMOTE_PATH)/kernel/sound/soc/bcm/snd-soc-merus-amp.ko /boot/overlays/merus-amp.dtbo ;\

install_pi :
	sudo scp /home/$(USER)/linux/sound/soc/codecs/snd-soc-ma2304xx.ko $(REMOTE_RPI):/$(REMOTE_PATH)/kernel/sound/soc/codecs/ ;\
	sudo scp /home/$(USER)/linux/sound/soc/bcm/snd-soc-merus-amp-max.ko $(REMOTE_RPI):/$(REMOTE_PATH)/kernel/sound/soc/bcm/ ;\
	sudo scp /home/$(USER)/linux/arch/arm/boot/dts/overlays/merus-amp-max.dtbo $(REMOTE_RPI):/boot/overlays/

crossinstallmodules:
	sudo rm -f -R /media/$(USER)/$(ROOT_SD)/lib/modules/$(KERNEL) ;\
	cd /home/$(USER)/linux ;\
	sudo make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- INSTALL_MOD_PATH=/media/$(USER)/$(ROOT_SD) modules_install ;\

crossinstallbuild:
	sudo rm -R /media/$(USER)/boot/kernel7l.img ;\
	sudo rm -R /media/$(USER)/boot/*.dtb ;\
	sudo rm -R /media/$(USER)/boot/overlays/*.dtb*
	sudo cp /home/$(USER)/linux/arch/arm/boot/zImage /media/$(USER)/boot/kernel7l.img ;\
	sudo cp /home/$(USER)/linux/arch/arm/boot/dts/*.dtb /media/$(USER)/boot/ ;\
	sudo cp /home/$(USER)/linux/arch/arm/boot/dts/overlays/*.dtb* /media/$(USER)/boot/overlays/
	
#----------------------------------------------------#

cleanlocaldtbo:
	sudo rm -f /boot/dts/overlays/merus-amp-max.dtbo

cfg:
	cd /home/$(USER)/linux ;\
	KERNEL=kernel7l ;\
	make bcm2711_defconfig

modules:
	cd /home/$(USER)/linux ;\
	make -j4 zImage modules dtbs ;\

installmodules:
	sudo rm -f -R /lib/modules/$(KERNEL) ;\
	cd /home/$(USER)/linux ;\
	sudo make modules_install ;\

installbuild:
	sudo cp /home/$(USER)/linux/arch/arm/boot/dts/*.dtb /boot/
	sudo cp /home/$(USER)/linux/arch/arm/boot/dts/overlays/*.dtb* /boot/overlays/
	sudo cp /home/$(USER)/linux/arch/arm/boot/dts/overlays/README /boot/overlays/
	sudo cp /home/$(USER)/linux/arch/arm/boot/zImage /boot/kernel7l.img
	sudo reboot
