% Experiment 5 - script decisions and formatted output
% Replace these values or use V=input('Voltage: ')
clear;
V=9; R=150; P=V^2/R;
fprintf('Power = %.2f W\n',P);
if R<=0
 disp('Invalid resistance');
elseif P>0.25
 disp('Resistor overloaded');
else
 disp('Resistor within rating');
end
assert(P>0.25);
disp('Lab 05 OK');
