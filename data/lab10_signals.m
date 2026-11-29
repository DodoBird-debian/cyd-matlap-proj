% Experiment 10 - communications / filter / FFT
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
