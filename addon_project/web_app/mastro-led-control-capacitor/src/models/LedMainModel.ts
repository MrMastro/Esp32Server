import DefaultConstants from "../constants/DefaultConstants";

export default class LedMainModel {
    aPConnection: boolean;
    textFieldActualHost: string;
    effect: string;
    deltaT: number;
    colors: { r: number; g: number; b: number }[];
    rgbCheck: boolean;
    ws2811Check: boolean;
    ws2811MatrixCheck: boolean;

    constructor(aPConnection = true, textFieldActualHost = "", effect = DefaultConstants.defaultEffectOption, deltaT = 500, colors = [{r:0,g:0,b:0}], rgbCheck = true, ws2811Check = true, ws2811MatrixCheck = true) {
        this.aPConnection = aPConnection;
        this.textFieldActualHost = textFieldActualHost;
        this.effect = effect;
        this.deltaT = deltaT;
        this.colors = colors;
        this.rgbCheck = rgbCheck;
        this.ws2811Check = ws2811Check;
        this.ws2811MatrixCheck = ws2811MatrixCheck;
    }
}