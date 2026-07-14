# Slingshot firmware

`z7` directory contains the application sources, not a complete standalone build project. The firmware is intended to be built as a bare-metal application for the ARM Cortex-A9 in the Zynq-7020 on a Digilent Eclypse Z7.

Before building, replace `src/config.h` with the `config.h` generated for the actual machine by the [Slingshot configurator](https://polskiatom.pl/slingshot) - the file stored in the repository is only a safety placeholder and deliberately stops compilation with `#error`. The generated file contains the coil count, timing tables, signal mappings, and build options matched to the mechanical and electrical configuration. It must not be replaced with a hand-written generic configuration.

The hardware platform is prepared with AMD/Xilinx Vivado. It defines the Zynq processing system, AXI GPIO peripherals, clocks, external ports, and FPGA bitstream. Exporting that design produces the hardware description used by the software tools, including the peripheral addresses exposed through `xparameters.h`.

AMD/Xilinx Vitis builds the C sources against a standalone board support package for `ps7_cortexa9_0`. Vitis supplies the ARM toolchain, startup code, linker script, low-level Xilinx libraries, and generated build files. The normal build produces an ELF application. The bench-test variant additionally defines `TRYB_STOLOWY=1` in the compiler settings.

The ELF file can be loaded through JTAG. For booting from a microSD card, it is combined with the first-stage boot loader and the Vivado bitstream into `BOOT.BIN`.

The repository does not currently include a Vivado project, an exported XSA, a Vitis workspace, or a command-line/CI build script. These platform-specific build artifacts must therefore be maintained separately from the application sources.
