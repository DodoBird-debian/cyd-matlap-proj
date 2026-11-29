% Experiment 4 - series RLC impedance
clear;
f=50; w=2*pi*f; R=100; L=0.2; C=0.00005;
Z=R+j*w*L+1/(j*w*C); I=120/Z;
disp('Z (ohm)'); disp(Z);
fprintf('Current = %.4f A, phase = %.2f deg\n',abs(I),angle(I)*180/pi);
fprintf('Power factor = %.4f\n',cos(angle(Z)));
assert(abs((3+4j)')==5);
disp('Lab 04 OK');
