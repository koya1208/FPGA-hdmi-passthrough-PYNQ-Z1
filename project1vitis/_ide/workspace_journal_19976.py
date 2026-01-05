# 2025-12-22T17:02:50.595855500
import vitis

client = vitis.create_client()
client.set_workspace(path="project1vitis")

platform = client.get_component(name="project1_platform")
status = platform.build()

status = platform.build()

comp = client.get_component(name="project1_component")
comp.build()

vitis.dispose()

vitis.dispose()

