# 2025-12-21T14:15:31.716163700
import vitis

client = vitis.create_client()
client.set_workspace(path="project1vitis")

advanced_options = client.create_advanced_options_dict(dt_overlay="0")

platform = client.create_platform_component(name = "project1_platform",hw_design = "$COMPONENT_LOCATION/../project1.xsa",os = "standalone",cpu = "ps7_cortexa9_0",domain_name = "standalone_ps7_cortexa9_0",generate_dtb = False,advanced_options = advanced_options,compiler = "gcc")

platform = client.get_component(name="project1_platform")
status = platform.build()

comp = client.create_app_component(name="project1_component",platform = "$COMPONENT_LOCATION/../project1_platform/export/project1_platform/project1_platform.xpfm",domain = "standalone_ps7_cortexa9_0")

comp = client.get_component(name="project1_component")
status = comp.import_files(from_loc="$COMPONENT_LOCATION/../..", files=["ddynclk.c", "ddynclk.h"], dest_dir_in_cmp = "src")

status = comp.import_files(from_loc="$COMPONENT_LOCATION/..", files=["project1gpt.c"], dest_dir_in_cmp = "src")

status = platform.build()

comp = client.get_component(name="project1_component")
comp.build()

status = platform.build()

comp.build()

vitis.dispose()

