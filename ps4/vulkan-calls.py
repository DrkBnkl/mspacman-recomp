#!/usr/bin/env python3
"""Schreibt fuer jede Vulkan-Funktion, die die Quellen rufen, eine kleine Funktion, die sie beim Treiber erfragt.

    vulkan-calls.py VULKAN_CORE_H AUSGABE QUELLORDNER...
"""
import pathlib
import re
import sys

header, out, *folders = sys.argv[1:]
used = set()
for folder in folders:
    for f in pathlib.Path(folder).rglob("*"):
        if f.suffix in (".cpp", ".h", ".c"):
            used |= set(re.findall(r"\b(vk[A-Z]\w+)\s*\(", f.read_text(errors="replace")))
text = pathlib.Path(header).read_text()
protos = {m[2]: (m[1], m[3]) for m in re.finditer(r"VKAPI_ATTR (\w+) VKAPI_CALL (vk\w+)\(([^;]*)\);", text)}
lines = ["// Erzeugt von ps4/vulkan-calls.py", "#include <vulkan/vulkan.h>", "", 'extern "C" void* ps4kit_vk_get_instance_proc_addr(void);', "",
         "namespace {", "VkInstance g_instance = VK_NULL_HANDLE;", "template <typename F>", "F find(const char* name) {",
         "    static const auto get = reinterpret_cast<PFN_vkGetInstanceProcAddr>(ps4kit_vk_get_instance_proc_addr());",
         "    return reinterpret_cast<F>(get(g_instance, name));", "}", "}  // namespace", "", 'extern "C" {']
for name in sorted(used & protos.keys()):
    ret, params = protos[name]
    params = " ".join(params.split())
    names = [] if params == "void" else [re.search(r"(\w+)(?:\[\d+\])?$", p.strip())[1] for p in params.split(",")]
    call = f"({', '.join(names)})"
    lines.append(f"VKAPI_ATTR {ret} VKAPI_CALL {name}({params}) {{")
    if name == "vkGetInstanceProcAddr":
        lines.append(f"    return reinterpret_cast<PFN_vkGetInstanceProcAddr>(ps4kit_vk_get_instance_proc_addr()){call};")
    elif name == "vkCreateInstance":
        lines += [f'    const VkResult r = find<PFN_{name}>("{name}"){call};', "    if (r == VK_SUCCESS)", "        g_instance = *pInstance;", "    return r;"]
    elif name.startswith("vkEnumerateInstance"):  # ohne Instanz zu erfragen
        lines.append(f"    return reinterpret_cast<PFN_{name}>(reinterpret_cast<PFN_vkGetInstanceProcAddr>(ps4kit_vk_get_instance_proc_addr())(VK_NULL_HANDLE, \"{name}\")){call};")
    else:
        lines += [f'    static const auto f = find<PFN_{name}>("{name}");', f"    {'' if ret == 'void' else 'return '}f{call};"]
    lines.append("}")
lines.append("}")
pathlib.Path(out).write_text("\n".join(lines) + "\n")
print(f"{len(used & protos.keys())} Vulkan-Funktionen")
