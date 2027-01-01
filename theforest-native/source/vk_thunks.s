/* GENERADO (tools/gen_vk.py): un trampolin por funcion vk* que importa el juego. La primera vez pide la funcion real
   a NVK (vk_resolve) y despues salta directo por la tabla g_vk_real. */
.text
.global vkt_vkGetPhysicalDeviceMemoryProperties
.type vkt_vkGetPhysicalDeviceMemoryProperties,%function
vkt_vkGetPhysicalDeviceMemoryProperties:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #0]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #0
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateBuffer
.type vkt_vkCreateBuffer,%function
vkt_vkCreateBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #8]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #1
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetBufferMemoryRequirements
.type vkt_vkGetBufferMemoryRequirements,%function
vkt_vkGetBufferMemoryRequirements:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #16]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #2
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceProperties
.type vkt_vkGetPhysicalDeviceProperties,%function
vkt_vkGetPhysicalDeviceProperties:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #24]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #3
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkBindBufferMemory
.type vkt_vkBindBufferMemory,%function
vkt_vkBindBufferMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #32]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #4
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkMapMemory
.type vkt_vkMapMemory,%function
vkt_vkMapMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #40]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #5
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkUnmapMemory
.type vkt_vkUnmapMemory,%function
vkt_vkUnmapMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #48]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #6
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkFlushMappedMemoryRanges
.type vkt_vkFlushMappedMemoryRanges,%function
vkt_vkFlushMappedMemoryRanges:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #56]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #7
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyBuffer
.type vkt_vkDestroyBuffer,%function
vkt_vkDestroyBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #64]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #8
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkFreeMemory
.type vkt_vkFreeMemory,%function
vkt_vkFreeMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #72]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #9
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkBeginCommandBuffer
.type vkt_vkBeginCommandBuffer,%function
vkt_vkBeginCommandBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #80]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #10
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkQueueSubmit
.type vkt_vkQueueSubmit,%function
vkt_vkQueueSubmit:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #88]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #11
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkEndCommandBuffer
.type vkt_vkEndCommandBuffer,%function
vkt_vkEndCommandBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #96]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #12
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkWaitForFences
.type vkt_vkWaitForFences,%function
vkt_vkWaitForFences:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #104]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #13
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkResetFences
.type vkt_vkResetFences,%function
vkt_vkResetFences:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #112]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #14
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdPipelineBarrier
.type vkt_vkCmdPipelineBarrier,%function
vkt_vkCmdPipelineBarrier:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #120]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #15
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdCopyBufferToImage
.type vkt_vkCmdCopyBufferToImage,%function
vkt_vkCmdCopyBufferToImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #128]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #16
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyImageView
.type vkt_vkDestroyImageView,%function
vkt_vkDestroyImageView:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #136]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #17
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyImage
.type vkt_vkDestroyImage,%function
vkt_vkDestroyImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #144]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #18
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroySampler
.type vkt_vkDestroySampler,%function
vkt_vkDestroySampler:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #152]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #19
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceFormatProperties
.type vkt_vkGetPhysicalDeviceFormatProperties,%function
vkt_vkGetPhysicalDeviceFormatProperties:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #160]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #20
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateImage
.type vkt_vkCreateImage,%function
vkt_vkCreateImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #168]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #21
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetImageMemoryRequirements
.type vkt_vkGetImageMemoryRequirements,%function
vkt_vkGetImageMemoryRequirements:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #176]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #22
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkBindImageMemory
.type vkt_vkBindImageMemory,%function
vkt_vkBindImageMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #184]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #23
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateSampler
.type vkt_vkCreateSampler,%function
vkt_vkCreateSampler:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #192]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #24
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateImageView
.type vkt_vkCreateImageView,%function
vkt_vkCreateImageView:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #200]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #25
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdCopyImageToBuffer
.type vkt_vkCmdCopyImageToBuffer,%function
vkt_vkCmdCopyImageToBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #208]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #26
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdClearColorImage
.type vkt_vkCmdClearColorImage,%function
vkt_vkCmdClearColorImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #216]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #27
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdClearDepthStencilImage
.type vkt_vkCmdClearDepthStencilImage,%function
vkt_vkCmdClearDepthStencilImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #224]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #28
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateShaderModule
.type vkt_vkCreateShaderModule,%function
vkt_vkCreateShaderModule:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #232]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #29
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateDescriptorSetLayout
.type vkt_vkCreateDescriptorSetLayout,%function
vkt_vkCreateDescriptorSetLayout:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #240]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #30
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreatePipelineLayout
.type vkt_vkCreatePipelineLayout,%function
vkt_vkCreatePipelineLayout:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #248]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #31
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyShaderModule
.type vkt_vkDestroyShaderModule,%function
vkt_vkDestroyShaderModule:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #256]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #32
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateGraphicsPipelines
.type vkt_vkCreateGraphicsPipelines,%function
vkt_vkCreateGraphicsPipelines:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #264]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #33
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateDescriptorPool
.type vkt_vkCreateDescriptorPool,%function
vkt_vkCreateDescriptorPool:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #272]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #34
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkAllocateDescriptorSets
.type vkt_vkAllocateDescriptorSets,%function
vkt_vkAllocateDescriptorSets:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #280]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #35
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateComputePipelines
.type vkt_vkCreateComputePipelines,%function
vkt_vkCreateComputePipelines:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #288]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #36
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkUpdateDescriptorSets
.type vkt_vkUpdateDescriptorSets,%function
vkt_vkUpdateDescriptorSets:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #296]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #37
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyFramebuffer
.type vkt_vkDestroyFramebuffer,%function
vkt_vkDestroyFramebuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #304]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #38
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroySwapchainKHR
.type vkt_vkDestroySwapchainKHR,%function
vkt_vkDestroySwapchainKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #312]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #39
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetQueryPoolResults
.type vkt_vkGetQueryPoolResults,%function
vkt_vkGetQueryPoolResults:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #320]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #40
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdResetQueryPool
.type vkt_vkCmdResetQueryPool,%function
vkt_vkCmdResetQueryPool:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #328]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #41
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdWriteTimestamp
.type vkt_vkCmdWriteTimestamp,%function
vkt_vkCmdWriteTimestamp:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #336]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #42
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetFenceStatus
.type vkt_vkGetFenceStatus,%function
vkt_vkGetFenceStatus:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #344]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #43
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBeginRenderPass
.type vkt_vkCmdBeginRenderPass,%function
vkt_vkCmdBeginRenderPass:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #352]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #44
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkAcquireNextImageKHR
.type vkt_vkAcquireNextImageKHR,%function
vkt_vkAcquireNextImageKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #360]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #45
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdSetViewport
.type vkt_vkCmdSetViewport,%function
vkt_vkCmdSetViewport:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #368]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #46
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdSetScissor
.type vkt_vkCmdSetScissor,%function
vkt_vkCmdSetScissor:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #376]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #47
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateFramebuffer
.type vkt_vkCreateFramebuffer,%function
vkt_vkCreateFramebuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #384]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #48
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdNextSubpass
.type vkt_vkCmdNextSubpass,%function
vkt_vkCmdNextSubpass:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #392]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #49
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdCopyBuffer
.type vkt_vkCmdCopyBuffer,%function
vkt_vkCmdCopyBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #400]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #50
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBindPipeline
.type vkt_vkCmdBindPipeline,%function
vkt_vkCmdBindPipeline:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #408]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #51
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBindDescriptorSets
.type vkt_vkCmdBindDescriptorSets,%function
vkt_vkCmdBindDescriptorSets:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #416]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #52
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdPushConstants
.type vkt_vkCmdPushConstants,%function
vkt_vkCmdPushConstants:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #424]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #53
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdDispatch
.type vkt_vkCmdDispatch,%function
vkt_vkCmdDispatch:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #432]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #54
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBindVertexBuffers
.type vkt_vkCmdBindVertexBuffers,%function
vkt_vkCmdBindVertexBuffers:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #440]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #55
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBindIndexBuffer
.type vkt_vkCmdBindIndexBuffer,%function
vkt_vkCmdBindIndexBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #448]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #56
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdDraw
.type vkt_vkCmdDraw,%function
vkt_vkCmdDraw:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #456]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #57
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdDrawIndexed
.type vkt_vkCmdDrawIndexed,%function
vkt_vkCmdDrawIndexed:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #464]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #58
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdDrawIndexedIndirect
.type vkt_vkCmdDrawIndexedIndirect,%function
vkt_vkCmdDrawIndexedIndirect:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #472]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #59
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdEndRenderPass
.type vkt_vkCmdEndRenderPass,%function
vkt_vkCmdEndRenderPass:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #480]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #60
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdBlitImage
.type vkt_vkCmdBlitImage,%function
vkt_vkCmdBlitImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #488]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #61
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdCopyImage
.type vkt_vkCmdCopyImage,%function
vkt_vkCmdCopyImage:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #496]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #62
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreatePipelineCache
.type vkt_vkCreatePipelineCache,%function
vkt_vkCreatePipelineCache:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #504]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #63
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPipelineCacheData
.type vkt_vkGetPipelineCacheData,%function
vkt_vkGetPipelineCacheData:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #512]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #64
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateInstance
.type vkt_vkCreateInstance,%function
vkt_vkCreateInstance:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #520]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #65
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateAndroidSurfaceKHR
.type vkt_vkCreateAndroidSurfaceKHR,%function
vkt_vkCreateAndroidSurfaceKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #528]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #66
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkEnumeratePhysicalDevices
.type vkt_vkEnumeratePhysicalDevices,%function
vkt_vkEnumeratePhysicalDevices:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #536]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #67
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkEnumerateDeviceExtensionProperties
.type vkt_vkEnumerateDeviceExtensionProperties,%function
vkt_vkEnumerateDeviceExtensionProperties:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #544]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #68
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceQueueFamilyProperties
.type vkt_vkGetPhysicalDeviceQueueFamilyProperties,%function
vkt_vkGetPhysicalDeviceQueueFamilyProperties:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #552]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #69
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceSurfaceSupportKHR
.type vkt_vkGetPhysicalDeviceSurfaceSupportKHR,%function
vkt_vkGetPhysicalDeviceSurfaceSupportKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #560]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #70
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceFeatures
.type vkt_vkGetPhysicalDeviceFeatures,%function
vkt_vkGetPhysicalDeviceFeatures:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #568]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #71
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateDevice
.type vkt_vkCreateDevice,%function
vkt_vkCreateDevice:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #576]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #72
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetDeviceProcAddr
.type vkt_vkGetDeviceProcAddr,%function
vkt_vkGetDeviceProcAddr:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #584]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #73
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetDeviceQueue
.type vkt_vkGetDeviceQueue,%function
vkt_vkGetDeviceQueue:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #592]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #74
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateCommandPool
.type vkt_vkCreateCommandPool,%function
vkt_vkCreateCommandPool:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #600]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #75
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkAllocateCommandBuffers
.type vkt_vkAllocateCommandBuffers,%function
vkt_vkAllocateCommandBuffers:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #608]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #76
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceSurfaceFormatsKHR
.type vkt_vkGetPhysicalDeviceSurfaceFormatsKHR,%function
vkt_vkGetPhysicalDeviceSurfaceFormatsKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #616]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #77
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateRenderPass
.type vkt_vkCreateRenderPass,%function
vkt_vkCreateRenderPass:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #624]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #78
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceSurfaceCapabilitiesKHR
.type vkt_vkGetPhysicalDeviceSurfaceCapabilitiesKHR,%function
vkt_vkGetPhysicalDeviceSurfaceCapabilitiesKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #632]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #79
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetPhysicalDeviceSurfacePresentModesKHR
.type vkt_vkGetPhysicalDeviceSurfacePresentModesKHR,%function
vkt_vkGetPhysicalDeviceSurfacePresentModesKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #640]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #80
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateSwapchainKHR
.type vkt_vkCreateSwapchainKHR,%function
vkt_vkCreateSwapchainKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #648]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #81
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkGetSwapchainImagesKHR
.type vkt_vkGetSwapchainImagesKHR,%function
vkt_vkGetSwapchainImagesKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #656]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #82
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateSemaphore
.type vkt_vkCreateSemaphore,%function
vkt_vkCreateSemaphore:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #664]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #83
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateFence
.type vkt_vkCreateFence,%function
vkt_vkCreateFence:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #672]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #84
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCreateQueryPool
.type vkt_vkCreateQueryPool,%function
vkt_vkCreateQueryPool:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #680]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #85
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkResetCommandBuffer
.type vkt_vkResetCommandBuffer,%function
vkt_vkResetCommandBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #688]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #86
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroyRenderPass
.type vkt_vkDestroyRenderPass,%function
vkt_vkDestroyRenderPass:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #696]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #87
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkQueuePresentKHR
.type vkt_vkQueuePresentKHR,%function
vkt_vkQueuePresentKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #704]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #88
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkCmdFillBuffer
.type vkt_vkCmdFillBuffer,%function
vkt_vkCmdFillBuffer:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #712]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #89
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDestroySurfaceKHR
.type vkt_vkDestroySurfaceKHR,%function
vkt_vkDestroySurfaceKHR:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #720]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #90
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkAllocateMemory
.type vkt_vkAllocateMemory,%function
vkt_vkAllocateMemory:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #728]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #91
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
.global vkt_vkDeviceWaitIdle
.type vkt_vkDeviceWaitIdle,%function
vkt_vkDeviceWaitIdle:
adrp x16, g_vk_real
add x16, x16, :lo12:g_vk_real
ldr x16, [x16, #736]
cbz x16, 1f
br x16
1:
sub sp, sp, #224
stp x0, x1, [sp]
stp x2, x3, [sp, #16]
stp x4, x5, [sp, #32]
stp x6, x7, [sp, #48]
stp x8, x30, [sp, #64]
stp q0, q1, [sp, #80]
stp q2, q3, [sp, #112]
stp q4, q5, [sp, #144]
stp q6, q7, [sp, #176]
mov w0, #92
bl vk_resolve
mov x16, x0
ldp q6, q7, [sp, #176]
ldp q4, q5, [sp, #144]
ldp q2, q3, [sp, #112]
ldp q0, q1, [sp, #80]
ldp x8, x30, [sp, #64]
ldp x6, x7, [sp, #48]
ldp x4, x5, [sp, #32]
ldp x2, x3, [sp, #16]
ldp x0, x1, [sp]
add sp, sp, #224
br x16
