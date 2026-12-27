code = '''
  double t;
  double position;
  double velocity;
  double torque_em;
  double torque_ext;
  double torque_net;
  double rotor_position;
  double rotor_velocity;
  double phase;
  double phase_velocity;
  double i_abc_a;
  double i_abc_b;
  double i_abc_c;
  double i_dq_d;
  double i_dq_q;
  double v_abc_a;
  double v_abc_b;
  double v_abc_c;
  double v_dq_d;
  double v_dq_q;
  double mech_power;
  double elec_power;
  double efficiency;
'''

for line in code.splitlines():
    words = line.strip().rstrip(';').split()
    if len(words) < 2: 
        continue
    type, name = words
    print(f'X({name}, {type})\\')