"""PROTOTYPE — throwaway ESPHome external component for the desk probe (issue #4).

One instance owns one UART bus: drains RX every loop pass, syncs Mini DGUS
(C6 A5) frames via the shared header-only parser, logs them, and proves the
inject path by sending one startup handshake frame. Not production code.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart

DEPENDENCIES = ["uart"]
MULTI_CONF = True
CODEOWNERS = ["@hcrohland"]

duo_probe_ns = cg.esphome_ns.namespace("duo_probe")
DuoProbe = duo_probe_ns.class_("DuoProbe", cg.Component, uart.UARTDevice)

CONFIG_SCHEMA = uart.UART_DEVICE_SCHEMA.extend({cv.GenerateID(): cv.declare_id(DuoProbe)})


async def to_code(config):
    var = cg.new_Pvariable(config["id"])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)