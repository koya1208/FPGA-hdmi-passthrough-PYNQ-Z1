# 2025-12-21T18:37:11.335603300
import vitis

client = vitis.create_client()
client.set_workspace(path="project1vitis")

platform = client.get_component(name="project1_platform")
status = platform.build()

status = platform.build()

comp = client.get_component(name="project1_component")
comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

status = platform.build()

comp.build()

vitis.dispose()

