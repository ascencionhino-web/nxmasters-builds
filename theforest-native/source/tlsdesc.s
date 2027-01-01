/* Resolver estatico de TLSDESC (AArch64). El codigo del juego llama:
     blr x_desc   ; x0 = &descriptor
   y debe devolver en x0 el desplazamiento desde TPIDR_EL0 hasta la variable.
   Con TLS estatico ese desplazamiento ya esta guardado en descriptor[1] (lo pone el loader).
   Solo toca x0, como pide la ABI de TLSDESC. */
.text
.balign 4
.global tlsdesc_resolver
.type tlsdesc_resolver, %function
tlsdesc_resolver:
    ldr x0, [x0, #8]
    ret
.size tlsdesc_resolver, .-tlsdesc_resolver
