"""ESPHome external component: Bezzera Duo bus bridge.

One instance owns both UART hubs of the halved CN6 line (display side +
mainboard side) and relays, sniffs, and injects frames (mode 0
pass-through + Override). Status of spec #11: scaffold (#12), pure protocol
core (#13), the bus-owning runtime — relay/sniff loop, Override injection,
own-request filtering (#14) — and observable sniffed frames via the
config-gated ``frame_log`` option (#16) are in; the entities land in a later
ticket.

ESPHome floor: 2026.12.0 (needs ``PayloadLengthU16BE`` and
``uart.claim_exclusive``; see docs/research/esphome-baseline.md on branch
``research/esphome-baseline``). ESPHome has no component-side version
manifest, so the floor is enforced by ``esphome: min_version:`` in the
reference YAMLs (atom-s3-lite.yaml here) and declared at this baseline.
Distribution: consumed via ``github://hcrohland/bezzera-duo-protocol@<tag>``
with ``refresh: never`` — pin both the component ref and the ESPHome version.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart
from esphome.const import CONF_ID
from esphome.types import ConfigType

DOMAIN = "duo_bridge"
DEPENDENCIES = ["uart"]
CODEOWNERS = ["@hcrohland"]

duo_bridge_ns = cg.esphome_ns.namespace("duo_bridge")
DuoBridge = duo_bridge_ns.class_("DuoBridge", cg.Component)

CONF_DISPLAY_UART_ID = "display_uart_id"
CONF_MAINBOARD_UART_ID = "mainboard_uart_id"
CONF_FRAME_LOG = "frame_log"

CONFIG_SCHEMA = cv.Schema(
    {
        # API gotcha from the probe: the component id needs cv.GenerateID().
        cv.GenerateID(): cv.declare_id(DuoBridge),
        cv.Required(CONF_DISPLAY_UART_ID): cv.use_id(uart.UARTComponent),
        cv.Required(CONF_MAINBOARD_UART_ID): cv.use_id(uart.UARTComponent),
        # Log every decoded sniffed frame (direction, VP/cmd, payload hex) at
        # debug log level — line debugging like the Arduino bridge's USB
        # protocol output (issue #16). Off by default; while off no frame
        # observer is attached, so the relay path costs nothing.
        cv.Optional(CONF_FRAME_LOG, default=False): cv.boolean,
    }
)


def _final_validate(config: ConfigType) -> ConfigType:
    # One instance owns both hubs: no second reader or writer on either UART
    # (a split reader would drop bytes from the relay path).
    uart.claim_exclusive(config, DOMAIN, conf_key=CONF_DISPLAY_UART_ID)
    uart.claim_exclusive(config, DOMAIN, conf_key=CONF_MAINBOARD_UART_ID)
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(
        var.set_display_uart(await cg.get_variable(config[CONF_DISPLAY_UART_ID]))
    )
    cg.add(
        var.set_mainboard_uart(
            await cg.get_variable(config[CONF_MAINBOARD_UART_ID])
        )
    )
    if config[CONF_FRAME_LOG]:
        # Config-gated (issue #16): attach the debug-logging frame observer
        # through the existing sniffing hook. Off by default — no observer,
        # nothing extra on the relay path.
        cg.add(
            var.set_frame_observer(
                cg.RawExpression("esphome::duo_bridge::make_frame_log_observer()")
            )
        )