% Experiment 3 - RC circuit curves
clear; figure;
t=linspace(0,0.05,160); R=1000; C=0.00001;
vc=5*(1-exp(-t/(R*C))); vr=5-vc;
plot(t,vc,'g-'); hold on; plot(t,vr,'r-');
grid on; title('RC charge: green Vc / red Vr');
xlabel('Time (s)'); ylabel('Voltage (V)');
assert(abs(vc(end)-4.96631)<0.001);
disp('Lab 03 OK');
