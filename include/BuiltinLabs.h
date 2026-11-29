#pragma once
struct BuiltinLab {const char* name; const char* source;};
static const BuiltinLab LABS[] = {
{"lab01_matrices.m", R"MATLAB(% Experiment 1 - creating and indexing matrices
clear; clc;
E=[12 15 18 14 16;20 22 25 21 24;8 9 10 11 12;30 28 32 31 29];
disp('Energy table (kWh)'); disp(E);
disp('Labs 1 and 4, all days'); disp(E([1 end],:));
X=E; X(2,3)=26;
assert(E(2,3)==25); assert(X(2,3)==26);
f=50:50:500; disp(f);
disp('Lab 01 OK');
)MATLAB"},
{"lab02_statistics.m", R"MATLAB(% Experiment 2 - statistics and elementwise operators
clear;
Temp=[48 59 65 56 51;36 42 47 41 39;55 58 60 52 48];
disp('Size / column mean / row mean');
disp(size(Temp)); disp(mean(Temp)); disp(mean(Temp,2));
disp('Column maxima / sorted values');
disp(max(Temp)); disp(sort(Temp));
t36=[-3.6 3.6]; disp(round(t36)); disp(fix(t36));
R=[100 220 330]; V=9; P=V^2./R;
disp('Resistor powers'); disp(P);
assert(max(max(Temp))==65); assert(sum([1 2 3])==6);
disp('Lab 02 OK');
)MATLAB"},
{"lab03_plotting.m", R"MATLAB(% Experiment 3 - RC circuit curves
clear; figure;
t=linspace(0,0.05,160); R=1000; C=0.00001;
vc=5*(1-exp(-t/(R*C))); vr=5-vc;
plot(t,vc,'g-'); hold on; plot(t,vr,'r-');
grid on; title('RC charge: green Vc / red Vr');
xlabel('Time (s)'); ylabel('Voltage (V)');
assert(abs(vc(end)-4.96631)<0.001);
disp('Lab 03 OK');
)MATLAB"},
{"lab04_complex.m", R"MATLAB(% Experiment 4 - series RLC impedance
clear;
f=50; w=2*pi*f; R=100; L=0.2; C=0.00005;
Z=R+j*w*L+1/(j*w*C); I=120/Z;
disp('Z (ohm)'); disp(Z);
fprintf('Current = %.4f A, phase = %.2f deg\n',abs(I),angle(I)*180/pi);
fprintf('Power factor = %.4f\n',cos(angle(Z)));
assert(abs((3+4j)')==5);
disp('Lab 04 OK');
)MATLAB"},
{"lab05_decisions.m", R"MATLAB(% Experiment 5 - script decisions and formatted output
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
)MATLAB"},
{"lab06_loops.m", R"MATLAB(% Experiment 6 - for / while / continue / break
clear;
V=9; Rs=100:100:500; P=zeros(1,length(Rs));
for k=1:length(Rs)
 P(k)=V^2/Rs(k);
end
disp('Resistor powers'); disp(P);
S=0; k=0;
while S<=100
 k=k+1; S=S+k;
end
fprintf('First sum above 100: N=%d S=%d\n',k,S);
assert(k==14); assert(S==105);
for k=1:20
 if k==2
  continue;
 end
 if k^2>200
  break;
 end
end
assert(k==15);
[seriesR,parallelR]=two_resistors(100,200);
assert(seriesR==300); assert(abs(parallelR-66.6667)<0.001);
disp('Lab 06 OK');
)MATLAB"},
{"lab07_text_bits.m", R"MATLAB(% Experiment 7 - text, ASCII, number bases
clear;
label='Voltage'; disp(label(1:3)); disp(upper(label));
disp(double('ABC')); disp(char([65 66 67]));
I=0.35; disp(['Load current = ' num2str(I) ' A']);
N=93; code=dec2bin(N,8); bits=code-'0';
disp(code); disp(bits); disp(dec2hex(N));
w=[128 64 32 16 8 4 2 1];
assert(sum(bits.*w)==N); assert(bin2dec(code)==N);
assert(hex2dec('5D')==93);
A=[1 1 0 1]; B=[0 1 1 1];
assert(and(A,B)==[0 1 0 1]); assert(xor(A,B)==[1 0 1 0]);
assert(not(A)==[0 0 1 0]);
assert(bitand(13,7)==5); assert(bitor(13,7)==15); assert(bitxor(13,7)==10); disp('Lab 07 OK');
)MATLAB"},
{"lab08_systems.m", R"MATLAB(% Experiment 8 - numerical systems and polynomial roots
clear;
R=[10 -2;-2 8]; V=[12;0]; I=R\V;
disp('Mesh currents (A)'); disp(I);
assert(max(abs(R*I-V))<0.0001);
c=[1 -5 6]; r=roots(c); disp('Roots of x^2-5x+6'); disp(r);
assert(max(abs(polyval(c,r)))<0.0001);
syms x y
p=expand((x+2)^3); disp(p);
q=simplify((x^2-9)/(x-3)); disp(q);
assert(double(subs(q,x,4))==7);
[xs,ys]=solve(x^2+y^2-25,x-y-1,x,y);
disp('Symbolic system solutions'); disp(xs); disp(ys);
assert(max(abs(xs.^2+ys.^2-25))<0.0001);
P=@(R) 100*R./(5+R).^2; disp(P([1 3 5]));
disp('Lab 08 OK');
)MATLAB"},
{"lab09_calculus.m", R"MATLAB(% Experiment 9 - symbolic and numerical calculus
clear; figure;
t=linspace(0,2,201); q=2*(1-exp(-3*t));
i=zeros(1,length(t)); dt=t(2)-t(1);
for k=2:length(t)-1
 i(k)=(q(k+1)-q(k-1))/(2*dt);
end
i(1)=6; i(end)=6*exp(-3*t(end));
plot(t,i,'c-'); grid on;
title('Current = derivative of charge'); xlabel('Time (s)'); ylabel('Current (A)');
area=0;
for k=2:length(t)
 area=area+(i(k)+i(k-1))*dt/2;
end
fprintf('Integrated current = %.4f C\n',area);
assert(abs(area-q(end))<0.002); syms x y k
f=x^4-2*x^2+5; d=diff(f); disp('Derivative'); disp(d);
assert(double(subs(d,x,1))==0);
assert(int(3*x^2+2,x,0,2)==12);
assert(abs(int(int(x+y,y,0,x),x,0,1)-0.5)<0.0001);
assert(abs(limit(sin(2*x)/x,x,0)-2)<0.0001);
assert(symsum(k^3,k,1,4)==100);
assert(abs(symsum(1/3^k,k,0,Inf)-1.5)<0.0001);
disp('Lab 09 OK');
)MATLAB"},
{"lab10_signals.m", R"MATLAB(% Experiment 10 - communications / filter / FFT
clear; figure;
Fs=200; t=0:1/Fs:0.995;
x=sin(2*pi*5*t); noise=0.15*cos(2*pi*70*t); xn=x+noise;
y=filter(ones(1,5)/5,1,xn);
plot(t,xn,'r-'); hold on; plot(t,y,'g-'); grid on;
title('Noisy signal / moving average'); xlabel('Time (s)'); ylabel('Amplitude');
spectrum=fft(x); restored=ifft(spectrum);
assert(max(abs(restored-x))<0.001);
z=conv([1 2 1],[1 -1]); assert(z==[1 1 -1 -1]);
sys=tf(1,[1 1]); response=step(sys,0:0.1:2);
assert(abs(response(end)-(1-exp(-2)))<0.001);
fprintf('SNR = %.2f dB\n',10*log10(mean(x.^2)/mean(noise.^2)));
disp('Lab 10 OK');
)MATLAB"},
};
static constexpr int LAB_COUNT=10;
static const BuiltinLab HELPERS[] = {
{"two_resistors.m", R"MATLAB(function [Rs,Rp] = two_resistors(R1,R2)
Rs=R1+R2;
Rp=R1*R2/(R1+R2);
end
)MATLAB"},
};
