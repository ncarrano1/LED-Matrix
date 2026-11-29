"""Parts table: one entry per reference. LCSC numbers were checked live on
jlcpcb.com on 2026-11-28 (see docs/bom.md)."""

R0603 = 'Resistor_SMD:R_0603_1608Metric'
C0603 = 'Capacitor_SMD:C_0603_1608Metric'
C0805 = 'Capacitor_SMD:C_0805_2012Metric'
LIB = 'led_matrix_driver'

PARTS = {}


def add(refs, lib, value, fp, lcsc, mpn, **kw):
    for r in refs:
        PARTS[r] = dict(lib=lib, value=value, fp=fp, lcsc=lcsc, mpn=mpn, **kw)


def rng(prefix, a, b):
    return ['%s%d' % (prefix, i) for i in range(a, b + 1)]


add(['U1'], 'MCU_ST_STM32F4:STM32F411CEUx', 'STM32F411CEU6',
    'Package_DFN_QFN:QFN-48-1EP_7x7mm_P0.5mm_EP5.6x5.6mm', 'C60420', 'STM32F411CEU6')
add(['U2'], 'Memory_Flash:W25Q128JVS', 'W25Q128JVSIQ', 'Package_SO:SOIC-8_5.3x5.3mm_P1.27mm', 'C97521', 'W25Q128JVSIQ')
add(['U3', 'U4'], LIB + ':SN74AHCT245PW', 'SN74AHCT245PWR', 'Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm', 'C10910', 'SN74AHCT245PWR')
add(['U5'], 'Regulator_Linear:AMS1117-3.3', 'AMS1117-3.3', 'Package_TO_SOT_SMD:SOT-223-3_TabPin2', 'C6186', 'AMS1117-3.3')
add(['U6'], 'Power_Protection:USBLC6-2SC6', 'USBLC6-2SC6', 'Package_TO_SOT_SMD:SOT-23-6', 'C7519', 'USBLC6-2SC6')
add(['Q1'], 'Transistor_FET:IRF7404', 'AO4407C', 'Package_SO:SOIC-8_3.9x4.9mm_P1.27mm', 'C469397', 'AO4407C')
add(['F1'], 'Device:Polyfuse', '5A PTC', 'Fuse:Fuse_2920_7451Metric', 'C910846', 'BSMD2920-500-16V')
add(['Y1'], 'Device:Crystal', '8MHz', 'Crystal:Crystal_SMD_5032-2Pin_5.0x3.2mm', 'C115962', 'X50328MSB2GI')
add(['FB1'], 'Device:FerriteBead', '600R', 'Inductor_SMD:L_0603_1608Metric', 'C1002', 'GZ1608D601TF')
add(['J1'], 'Connector:Barrel_Jack_Switch', '5V DC IN 5.5x2.0', 'led_matrix_driver:BarrelJack_XKB_DC-005-5A-2.0', 'C381116', 'DC-005-5A-2.0')
add(['J2'], 'Connector:Screw_Terminal_01x02', 'PANEL 5V OUT', 'TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal', 'C8465', 'WJ500V-5.08-2P')
add(['J3'], LIB + ':HUB75_2x08', 'HUB75', 'Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical', 'C492443', 'BH254V-16P')
add(['J4'], 'Connector:USB_C_Receptacle_USB2.0_16P', 'USB-C', 'Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12', 'C165948', 'TYPE-C-31-M-12')
add(['P1'], LIB + ':SWD_2x05', 'SWD', 'Connector_PinHeader_1.27mm:PinHeader_2x05_P1.27mm_Vertical_SMD', 'C2935458', 'PZ127VS-12-10-H10-A38')
add(['SW1'], 'Switch:SW_Push', 'RESET', 'Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A', 'C318884', 'TS-1187A-B-A-B')
add(['SW2'], 'Switch:SW_Push', 'BOOT0', 'Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A', 'C318884', 'TS-1187A-B-A-B')
add(['SW3'], 'Switch:SW_Push', 'USER', 'Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A', 'C318884', 'TS-1187A-B-A-B')
add(['D1'], 'Device:LED', 'GREEN', 'LED_SMD:LED_0805_2012Metric', 'C2297', 'KT-0805G')
add(['D2'], 'Device:LED', 'YELLOW', 'LED_SMD:LED_0805_2012Metric', 'C2296', 'KT-0805Y')
add(['C1', 'C2'], 'Device:C_Polarized', '470uF', 'Capacitor_SMD:CP_Elec_8x10', 'C164069', 'VZH471M1CTR-0810')
add(['C3', 'C4'], 'Device:C', '22uF', C0805, 'C45783', 'CL21A226MAQNNNE')
add(['C5', 'C6', 'C7'], 'Device:C', '10uF', C0805, 'C15850', 'CL21A106KAYNNNE')
add(['C8'], 'Device:C_Polarized', '100uF', 'Capacitor_Tantalum_SMD:CP_EIA-3528-21_Kemet-B', 'C16133', 'TAJB107K006RNJ')
add(['C9', 'C10'], 'Device:C', '4.7uF', C0603, 'C19666', 'CL10A475KO8NNNC')
add(['C11'], 'Device:C', '1uF', C0603, 'C15849', 'CL10A105KB8NNNC')
add(rng('C', 12, 23), 'Device:C', '100nF', C0603, 'C14663', 'CC0603KRX7R9BB104')
add(['C24', 'C25'], 'Device:C', '30pF', C0603, 'C1658', '0603CG300J500NT')
add(rng('R', 1, 14), 'Device:R_US', '33', R0603, 'C23140', '0603WAF330JT5E')
add(rng('R', 15, 22), 'Device:R_US', '10k', R0603, 'C25804', '0603WAF1002T5E')
add(['R23'], 'Device:R_US', '15k', R0603, 'C22809', '0603WAF1502T5E')
add(['R24', 'R25'], 'Device:R_US', '5.1k', R0603, 'C23186', '0603WAF5101T5E')
add(['R26', 'R27'], 'Device:R_US', '1k', R0603, 'C21190', '0603WAF1001T5E')
add(['TP1'], 'Connector:TestPoint', '5V', 'TestPoint:TestPoint_Pad_D2.0mm', '', '', bom=False)
add(['TP2'], 'Connector:TestPoint', '3V3', 'TestPoint:TestPoint_Pad_D2.0mm', '', '', bom=False)
add(['TP3'], 'Connector:TestPoint', 'GND', 'TestPoint:TestPoint_Pad_D2.0mm', '', '', bom=False)
add(rng('H', 1, 4), 'Mechanical:MountingHole', 'M3', 'MountingHole:MountingHole_3.2mm_M3', '', '', bom=False)
