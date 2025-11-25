obj-m += rolling_shutter.o
obj-m += xvs_sim.o
obj-m += led_receiver.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all: 
	make -C $(KDIR) M=$(PWD) modules

clean:
	make -C $(KDIR) M=$(PWD) clean
