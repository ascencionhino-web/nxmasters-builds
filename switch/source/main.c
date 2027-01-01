/*
 * The Forest NX (nativo Horizon) — Hito 1: arranque + init Vulkan.
 * Hecho por Ascencion H.O y su equipo (NxMastersTeam).
 *
 * Solo prueba que el NRO enlaza el driver mesa (NVK, de fh2-nvk) y que Vulkan
 * inicializa en la Switch: crea instancia + dispositivo, loguea el GPU, y espera.
 * Sin ventana/swapchain todavia (eso es el Hito 2).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <switch.h>
#include <vulkan/vulkan.h>

static FILE *g_log = NULL;
static void LOG(const char *fmt, ...) {
    char buf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    printf("%s\n", buf);              /* consola en pantalla */
    if (g_log) { fprintf(g_log, "%s\n", buf); fflush(g_log); }
    consoleUpdate(NULL);
}

extern void tfnx_mostrar_creditos(int segundos);

int main(int argc, char **argv) {
    tfnx_mostrar_creditos(6);   /* pantalla de creditos antes de la consola/Vulkan */
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);

    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/theforest-nx", 0777);
    g_log = fopen("sdmc:/switch/theforest-nx/boot.log", "w");

    LOG("=== The Forest NX (nativo) — Hito 1: init Vulkan ===");
    LOG("Hecho por Ascencion H.O y su equipo");

    /* El NVK de mesa pide este flag antes de crear la instancia. */
    setenv("NVK_I_WANT_A_BROKEN_VULKAN_DRIVER", "1", 1);

    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "TheForestNX",
        .applicationVersion = VK_MAKE_VERSION(0,1,0),
        .pEngineName = "Peninsula-NX",
        .apiVersion = VK_API_VERSION_1_1,
    };
    VkInstanceCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
    };
    VkInstance inst = VK_NULL_HANDLE;
    VkResult r = vkCreateInstance(&ici, NULL, &inst);
    LOG("vkCreateInstance -> %d", (int)r);
    if (r != VK_SUCCESS) { LOG("FALLO: no se pudo crear la instancia Vulkan"); goto idle; }

    uint32_t n = 0;
    r = vkEnumeratePhysicalDevices(inst, &n, NULL);
    LOG("vkEnumeratePhysicalDevices -> %d  (gpus=%u)", (int)r, n);
    if (r != VK_SUCCESS || n == 0) { LOG("FALLO: sin dispositivos fisicos"); goto idle; }

    VkPhysicalDevice phys[4]; if (n > 4) n = 4;
    vkEnumeratePhysicalDevices(inst, &n, phys);
    VkPhysicalDevice gpu = phys[0];

    VkPhysicalDeviceProperties pp;
    vkGetPhysicalDeviceProperties(gpu, &pp);
    LOG("GPU: %s", pp.deviceName);
    LOG("Vulkan del driver: %u.%u.%u",
        VK_VERSION_MAJOR(pp.apiVersion), VK_VERSION_MINOR(pp.apiVersion), VK_VERSION_PATCH(pp.apiVersion));

    uint32_t qn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &qn, NULL);
    VkQueueFamilyProperties qf[8]; if (qn > 8) qn = 8;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &qn, qf);
    uint32_t qfi = UINT32_MAX;
    for (uint32_t i = 0; i < qn; i++)
        if (qf[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) { qfi = i; break; }
    LOG("cola grafica/computo: familia %d (de %u)", (int)qfi, qn);
    if (qfi == UINT32_MAX) { LOG("FALLO: sin cola grafica/computo"); goto idle; }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = qfi, .queueCount = 1, .pQueuePriorities = &prio,
    };
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
    };
    VkDevice dev = VK_NULL_HANDLE;
    r = vkCreateDevice(gpu, &dci, NULL, &dev);
    LOG("vkCreateDevice -> %d", (int)r);
    if (r != VK_SUCCESS) { LOG("FALLO: no se pudo crear el dispositivo"); goto idle; }

    VkQueue q = VK_NULL_HANDLE;
    vkGetDeviceQueue(dev, qfi, 0, &q);
    LOG("vkGetDeviceQueue -> %s", q ? "ok" : "null");

    LOG("");
    LOG(">>> HITO 1 OK: Vulkan (NVK) inicializa en tu Switch. <<<");
    LOG("Log guardado en sdmc:/switch/theforest-nx/boot.log");

idle:
    LOG("");
    LOG("Presiona + para salir.");
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    if (g_log) fclose(g_log);
    consoleExit(NULL);
    return 0;
}
