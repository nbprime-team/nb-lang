/* 位置无关模块：链接地址 0，按偏移表调用。
 *
 * .data 并进 .text 是有意的：模块镜像会被 loader 拷进**可写**的 arena 内存，
 * 然后按 R_ARM_ABS32 就地重定位，所以"只读代码段/可写数据段"的区分在这里
 * 没有意义；合并成一段能让镜像连续、少一次段间对齐（objcopy 也不会再把 6 字节
 * 的 .data 落在最后一页外面）。.bss 仍然独立：它不由镜像携带，装载时清零。
 */
SECTIONS
{
  . = 0;
  .text : { *(.text*) *(.rodata*) *(.data*) }
  .bss  : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }
}
