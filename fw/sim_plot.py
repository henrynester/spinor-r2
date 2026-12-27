import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

def plot(fname, cols):
    df = pd.read_csv(f'sim-results/{fname}.csv')
    # for col in df.columns:
    #     print(col)

    dt = 25e-6
    ts = np.arange(0, len(df)) * dt

    fig, ax = plt.subplots()
    fig.set_size_inches(6,4)
    ax.set_title(fname)
    ax.set_xlabel('t (s)')

    for col in cols:
        ax.plot(ts, df[col], label=col)

    ax.legend()

# plot('VoltageAbc_mode', ['position'])
# plot('VoltageDq_mode', ['velocity'])
# plot('VoltageDq_mode', ['mtr.phase', 'ctl.phase', 'mtr.velocity', 'mtr.v_dq.q', 'ctl.v_dq.q'])

# plot('CurrentDq_mode', ['mtr.i_dq.q', 'ctl.arg2'])
# plot('CurrentDq_mode', ['ctl.v_dq.q', 'ctl.i_dq_err_integral.q'])

plot('Position', ['motor.position', 'controller.ref_position'])
plot('Position', ['motor.velocity'])
plot('Position', ['motor.torque_em', 'motor.torque_net'])
plot('Position', ['motor.phase_velocity'])

# plot('Position', ['mtr.i_dq.q', 'ctl.ref_i_dq.q'])
# plot('Position', ['ctl.v_dq_limited.d', 'ctl.v_dq_limited.q'])

# plot('Position', ['ctl.torque', 'ctl.ref_torque', 'ctl.velocity', 'ctl.velocity_filt'])
# plot('Velocity', ['ctl.arg2', 'mtr.velocity'])
# plot('Velocity', ['ctl.torque'])
# plot('Velocity', ['ctl.ref_position', 'mtr.position'])









plt.show()
