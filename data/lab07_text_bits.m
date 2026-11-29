% Experiment 7 - text, ASCII, number bases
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
