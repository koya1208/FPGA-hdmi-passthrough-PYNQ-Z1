# 2025-12-22T16:56:50.750038400
import vitis

client = vitis.create_client()
client.set_workspace(path="project1vitis")

comp = client.get_component(name="project1_component")
status = comp.import_files(from_loc="$COMPONENT_LOCATION/..", files=["hdmipassthrough.c"], dest_dir_in_cmp = "src")

platform = client.get_component(name="project1_platform")
status = platform.build()

comp = client.get_component(name="project1_component")
comp.build()

vitis.dispose()

